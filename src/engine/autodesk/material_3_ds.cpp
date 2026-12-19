#include "engine/autodesk/autodesk_model.hpp"

#include "engine/autodesk/autodesk_reader.hpp"
#include "engine/autodesk/texture_map_3ds.hpp"
#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/unicode.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace engine {
namespace {
constexpr std::uint32_t textured_material_flags = 0x100004;

constexpr std::uint32_t two_sided_material_flag = 0x80;

constexpr std::uint32_t OPAQUE_ALPHA_MASK = 0xff000000;

constexpr std::int32_t MAXIMUM_SHININESS = 0x80;

std::uint8_t reflection_strength_byte(float strength) {
    if (!(strength > 0)) {
        return 0;
    }
    if (!(strength < 1.0f)) {
        return UINT8_MAX;
    }
    auto const scaled = strength * 255.0f;
    return static_cast<std::uint8_t>(static_cast<std::int32_t>(scaled + (scaled < 0 ? -0.49999988f : 0.5f)));
}

FilePath texture_file_path(std::string const& name) {
    FilePath path;
    if (is_ascii(name.c_str()) || is_valid_utf8(name.c_str())) {
        path.assign_string(name);
        return path;
    }
    std::string converted;
    windows_1252_to_utf8(name.c_str(), converted);
    path.assign_string(converted);
    return path;
}

struct TexturePath {
    FilePath value;

    explicit TexturePath(std::string const& name) : value(texture_file_path(name)) {}

    TexturePath(TexturePath const&) = delete;
    TexturePath& operator=(TexturePath const&) = delete;

    FilePath* path() {
        return &value;
    }
};
}

std::uint8_t autodesk::Material_3DS::channel_from_specular(std::uint8_t channel, std::uint16_t strength) {
    auto const product = static_cast<double>(channel) * static_cast<double>(strength);
    auto const rounded = static_cast<std::int32_t>(biased_for_rounding(product / 100.0));
    auto const positive = rounded > 0 ? rounded : 0;
    return static_cast<std::uint8_t>(static_cast<std::uint32_t>(positive) < UINT8_MAX ? positive : UINT8_MAX);
}

IntrusivePointer<Material> autodesk::Material_3DS::convert_material(bool two_sided_enabled) const {
    auto material = Material::create();
    material->set_name(name);
    material->flags = 0;
    if (two_sided_enabled && two_sided) {
        material->flags = two_sided_material_flag;
    }
    std::unique_ptr<MaterialTextures> textures;
    material->color = OPAQUE_ALPHA_MASK | (static_cast<std::uint32_t>(diffuse.blue) << 16) |
                             (static_cast<std::uint32_t>(diffuse.green) << 8) | diffuse.red;
    auto const* const texture = texture_map.get();
    if (texture != nullptr && texture->has_file_name()) {
        TexturePath path(texture->file_name);
        material->set_texture_moved(*path.path());
        material->flags = material->flags | textured_material_flags;
    } else {
        FilePath empty;
        material->set_texture_moved(empty);
    }
    auto const* const reflection = reflection_map.get();
    if (reflection != nullptr && reflection->has_file_name()) {
        textures = make_material_textures();
        {
            TexturePath path(reflection->file_name);
            textures->set_reflection_map(*path.path());
        }
        auto const strength = static_cast<float>(static_cast<std::int16_t>(reflection->percent)) / 100.0f;
        textures->reflection_strength = reflection_strength_byte(strength);
    }
    auto const* const bump = bump_map.get();
    if (bump != nullptr && bump->has_file_name()) {
        auto const percent = bump->percent;
        auto const bump_percent = bump->bump_percent;
        auto const from_percent = static_cast<float>(static_cast<std::int16_t>(percent)) / 100.0f * 4.0f;
        auto const chosen = percent == 0 ? 0.0f : from_percent;
        auto const height_scale = bump_percent == 0 ? chosen : static_cast<float>(bump_percent) / 100.0f;
        if (!textures) {
            textures = make_material_textures();
        }
        TexturePath path(bump->file_name);
        textures->set_bump_map(*path.path(), height_scale);
    }
    PackedColor specular_color;
    specular_color.set_red(channel_from_specular(specular.red, shininess_strength));
    specular_color.set_green(channel_from_specular(specular.green, shininess_strength));
    specular_color.set_blue(channel_from_specular(specular.blue, shininess_strength));
    specular_color.set_alpha(UINT8_MAX);
    auto const scaled_shininess = static_cast<std::int32_t>(biased_for_rounding(static_cast<double>(shininess) / 100.0 * 128.0));
    auto const limited_shininess = scaled_shininess < MAXIMUM_SHININESS ? scaled_shininess : MAXIMUM_SHININESS;
    material->set_specular(specular_color.channels, static_cast<std::uint32_t>(limited_shininess > 0 ? limited_shininess : 0));
    auto const scaled_transparency = static_cast<std::int32_t>(biased_for_rounding(static_cast<double>(transparency) * 2.55));
    auto const positive_transparency = scaled_transparency > 0 ? scaled_transparency : 0;
    auto const alpha = static_cast<std::uint8_t>(static_cast<std::uint32_t>(positive_transparency) < UINT8_MAX ? positive_transparency : UINT8_MAX);
    PackedColor color{.channels = material->color};
    color.set_alpha(static_cast<std::uint8_t>(alpha ^ UINT8_MAX));
    material->color = color.channels;
    if (textures) {
        material->set_textures(textures);
    }
    return material;
}
}

namespace engine::autodesk {
void Material_3DS::set_name(char const* text) {
    name.assign(text);
}

void Material_3DS::set_texture_map(TextureMapReference& map) {
    texture_map = std::move(map);
}

void Material_3DS::set_reflection_map(TextureMapReference& map) {
    reflection_map = std::move(map);
}

void Material_3DS::set_bump_map(TextureMapReference& map) {
    bump_map = std::move(map);
}
}
