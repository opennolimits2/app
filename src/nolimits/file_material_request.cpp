#include "nolimits/file_material_request.hpp"

#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/locale_scope.hpp"
#include "engine/log_function.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/material_cache.hpp"

#include <array>
#include <string>

namespace nolimits {
namespace {
constexpr auto signed_variant_flags = TextureFillFlag::directory_layout | TextureFillFlag::signed_add_map;
}

void FileMaterialRequest::read_bump_scale() {
    auto const file = engine::open_file(bump_scale_file);
    auto valid = false;
    if (file != nullptr && file->open_for_reading()) {
        std::string line;
        file->read_line(line);
        if (!line.empty()) {
            engine::ClassicLocaleScope locale;
            auto const scale = static_cast<float>(engine::to_double(line.c_str(), nullptr));
            textured.parameter = scale;
            valid = scale > 0.0f;
        }
        file->close();
    }
    if (valid) {
        return;
    }
    std::string text;
    bump_scale_file.get_text(text);
    engine::log_warning("bumpmap: %s not found or invalid\n", text.c_str());
    textured.texture(MaterialTextureSlot::normal).clear();
}

bool FileMaterialRequest::find_material_texture_file(engine::JobState& job, engine::FilePath const& base_path, char const* map_name, char const* suffix,
                                                     bool directory_layout, bool numbered_variants, bool generate_missing, engine::FilePath& found_path) {
    if (find_material_texture_with_extension(job, base_path, map_name, suffix, directory_layout, numbered_variants, generate_missing, ".png",
                                             found_path)) {
        return true;
    }
    if (find_material_texture_with_extension(job, base_path, map_name, suffix, directory_layout, numbered_variants, generate_missing, ".tga",
                                             found_path)) {
        return true;
    }
    if (find_material_texture_with_extension(job, base_path, map_name, suffix, directory_layout, numbered_variants, generate_missing, ".bmp",
                                             found_path)) {
        return true;
    }
    if (find_material_texture_with_extension(job, base_path, map_name, suffix, directory_layout, numbered_variants, generate_missing, ".jpg",
                                             found_path)) {
        return true;
    }
    found_path.clear();
    return false;
}

void FileMaterialRequest::fill_texture_paths(engine::FilePath const& base_path, TextureFillFlag const& fill_flags) {
    auto& textured = this->textured;
    engine::JobState job;
    auto const flags = fill_flags;
    auto const signed_variant = (flags & signed_variant_flags) == signed_variant_flags;
    auto const directory_layout = has_flag(flags, TextureFillFlag::directory_layout);
    auto const generate_missing = has_flag(flags, TextureFillFlag::generate_missing);
    auto const locate = [&](char const* plain_name, char const* underscored_name, engine::FilePath& destination) {
        return find_material_texture_file(job, base_path, signed_variant ? "texturemap" : plain_name, signed_variant ? underscored_name : "",
                                          directory_layout, signed_variant, generate_missing, destination);
    };
    auto& diffuse = textured.texture(MaterialTextureSlot::diffuse);
    if (directory_layout) {
        if (!find_material_texture_file(job, base_path, "texturemap", "", true, signed_variant, generate_missing, diffuse)) {
            diffuse.assign(base_path);
            diffuse.append_component("texturemap.jpg");
        }
    } else {
        diffuse.assign(base_path);
    }
    {
        engine::FilePath setup_path = base_path;
        if (!directory_layout) {
            setup_path.remove_extension();
            setup_path.append(".nl2imat1");
        } else if (signed_variant) {
            setup_path.append_component("texturemap");
            setup_path.append(".nl2imat1");
        } else {
            setup_path.append_component("matsetup.nl2imat1");
        }
        if (engine::File::path_exists(setup_path)) {
            material_setup_file.assign(setup_path);
        }
    }
    locate("signedaddmap", "_signedaddmap", textured.texture(MaterialTextureSlot::signed_add));
    if (has_flag(flags, TextureFillFlag::color_map)) {
        locate("colormap", "_colormap", textured.texture(MaterialTextureSlot::color));
    }
    if (textured.texture(MaterialTextureSlot::color).text.empty()) {
        locate("colormapmul", "_colormapmul", textured.texture(MaterialTextureSlot::color));
        if (!textured.texture(MaterialTextureSlot::color).text.empty()) {
            textured.color_multiply = true;
        }
    }
    locate("opacitymap", "_opacitymap", textured.texture(MaterialTextureSlot::opacity));
    locate("ambientmap", "_ambientmap", textured.texture(MaterialTextureSlot::ambient));
    if (has_flag(flags, TextureFillFlag::normal_map)) {
        auto& normal = textured.texture(MaterialTextureSlot::normal);
        locate("normalmap", "_normalmap", normal);
        if (normal.text.empty()) {
            locate("bumpmap", "_bumpmap", normal);
            if (!normal.text.empty()) {
                bump_scale_file.assign(base_path);
                if (directory_layout) {
                    bump_scale_file.append_component("bumpmap_scale.txt");
                } else {
                    bump_scale_file.remove_extension();
                    bump_scale_file.append("_bumpmap_scale.txt");
                }
                if (!engine::File::path_exists(bump_scale_file)) {
                    bump_scale_file.clear();
                }
            }
        }
    }
    if (has_flag(flags, TextureFillFlag::specular_map)) {
        locate("specularmap", "_specularmap", textured.texture(MaterialTextureSlot::specular));
    }
    if (has_flag(flags, TextureFillFlag::metallic_map)) {
        locate("metallicmap", "_metallicmap", textured.texture(MaterialTextureSlot::metallic));
    }
    if (has_flag(flags, TextureFillFlag::smoothness_map)) {
        auto& smoothness = textured.texture(MaterialTextureSlot::smoothness);
        locate("smoothnessmap", "_smoothnessmap", smoothness);
        if (smoothness.text.empty()) {
            locate("roughnessmap", "_roughnessmap", smoothness);
            if (!smoothness.text.empty()) {
                textured.roughness_map = true;
            }
        }
    }
}
}
