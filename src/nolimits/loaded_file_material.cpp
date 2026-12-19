#include "engine/color.hpp"
#include "engine/error_object.hpp"
#include "engine/file_system.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/string_tools.hpp"
#include "engine/xml.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/file_material_request.hpp"
#include "nolimits/material_cache.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace nolimits {
namespace {
constexpr std::uint32_t bump_option_bit = 0x2;
constexpr float CHANNEL_MAXIMUM = 255.0f;

}

bool FileMaterialRequest::read_material_setup(engine::JobState& job, std::uint32_t options) {
    engine::XMLDocumentScope scope;
    auto& document = scope.document;
    engine::ErrorObjectReference error = document.load_path(material_setup_file);
    if (error != nullptr) {
        job.add_load_error(error);
        return false;
    }
    auto* const root = document.root.get();
    if (root == nullptr || root->name != "root") {
        return false;
    }
    auto* const setup = root->find_tag_element("matsetup");
    if (setup == nullptr) {
        return false;
    }
    double value = 0;
    if ((options & bump_option_bit) != 0) {
        if (setup->get_tag_double("bumpmapscale", value)) {
            textured.parameter = static_cast<float>(value);
        }
    }
    if (setup->has_tag_element("use_blend_color_only")) {
        textured.blend_color_only = true;
    }
    if (setup->has_tag_element("ignore_diffuse_map")) {
        textured.ignore_diffuse_map = true;
    }
    engine::Vector3<float> diffuse;
    if (setup->get_tag_vector3("default_diffuse_srgb", diffuse)) {
        diffuse.x = diffuse.x / CHANNEL_MAXIMUM;
        diffuse.y = diffuse.y / CHANNEL_MAXIMUM;
        diffuse.z = diffuse.z / CHANNEL_MAXIMUM;
        textured.default_diffuse_color.set_red_fraction(diffuse.x);
        textured.default_diffuse_color.set_green_fraction(diffuse.y);
        textured.default_diffuse_color.set_blue_fraction(diffuse.z);
        textured.default_diffuse_color.set_alpha(0xff);
    }
    auto* const workflow = setup->find_tag_element("pbr_workflow");
    if (workflow == nullptr) {
        return false;
    }
    if (workflow->get_tag_double("default_metallic", value)) {
        textured.default_metallic = static_cast<float>(value);
    }
    if (workflow->get_tag_double("default_smoothness", value)) {
        textured.default_smoothness = static_cast<float>(value);
    }
    auto specular_converted = workflow->get_tag_text("convertSpecularMapToSmoothnessMap", textured.names[0]);
    if (specular_converted) {
        engine::trim(textured.names[0]);
        textured.texture(MaterialTextureSlot::smoothness).assign(textured.texture(MaterialTextureSlot::specular));
    }
    if (workflow->get_tag_text("convertColorMapToMetallicMap", textured.names[2])) {
        engine::trim(textured.names[2]);
        textured.texture(MaterialTextureSlot::metallic).assign(textured.texture(MaterialTextureSlot::color));
    } else if (workflow->get_tag_text("convertSpecularMapToMetallicMap", textured.names[2])) {
        engine::trim(textured.names[2]);
        textured.texture(MaterialTextureSlot::metallic).assign(textured.texture(MaterialTextureSlot::specular));
        specular_converted = true;
    }
    if (workflow->get_tag_text("processColorMap", textured.names[1])) {
        engine::trim(textured.names[1]);
    }
    if (specular_converted) {
        textured.texture(MaterialTextureSlot::specular).clear();
    }
    return true;
}

engine::IntrusivePointer<engine::RefObject> MaterialTexturePath::loaded_file_material(void* material_loader, std::shared_ptr<engine::Texture> fallback,
                                                                              std::uint32_t const& options, std::uint16_t const& flags) const {
    auto& job = *static_cast<engine::JobState*>(material_loader);
    engine::IntrusivePointer<engine::RefObject> result;
    {
        auto const option_bits = options;
        auto const scale_bit = option_bits >> 4;
        auto const group_bits = option_bits >> 2;
        auto const bump_bit = option_bits & bump_option_bit;
        auto const color_map_bit_value = bump_bit >> 1;
        auto const request_surface_type = static_cast<std::uint32_t>(surface_type);
        FileMaterialRequest request;
        auto& textured = request.textured;
        textured.uses_color_map = (options & 1) == 0;
        textured.parameter = 0;
        {
            engine::FilePath unused_path;
            auto const group = static_cast<std::uint32_t>(texture_group);
            auto const variant_flags = (group & 2) != 0 ? 0x81u : 1u;
            auto fill_low = (group & 1) != 0 ? variant_flags : 0u;
            if (textured.uses_color_map) {
                fill_low |= 2;
            }
            bit_insert(fill_low, color_map_bit_value, 2, 1);
            bit_insert(fill_low, group_bits, 3, 2);
            auto fill_high = (group << 4) & 0x40;
            bit_insert(fill_high, scale_bit, 5, 1);
            auto const fill_flags = static_cast<TextureFillFlag>(fill_high | fill_low);
            request.fill_texture_paths(path, fill_flags);
            if (bump_bit != 0 && !request.bump_scale_file.text.empty()) {
                request.read_bump_scale();
            }
            auto pbr_workflow_found = false;
            if (!request.material_setup_file.text.empty()) {
                pbr_workflow_found = request.read_material_setup(job, options);
            }
            if (pbr_workflow_found) {
                textured.pbr_workflow = true;
            } else if (!textured.texture(MaterialTextureSlot::metallic).text.empty()) {
                textured.pbr_workflow = true;
            } else {
                textured.pbr_workflow = !textured.texture(MaterialTextureSlot::smoothness).text.empty();
            }
            textured.flags = flags;
            textured.color = static_cast<std::int32_t>(color);
            result = textured_material(material_loader, request_surface_type, textured, fallback);
        }
    }
    return result;
}
}
