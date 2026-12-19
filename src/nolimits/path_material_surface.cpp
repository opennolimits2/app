#include "nolimits/paths.hpp"

#include "engine/engine_textures.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/item_list.hpp"
#include "engine/material.hpp"
#include "engine/shader_program.hpp"
#include "engine/text_format.hpp"
#include "engine/texture_load_options.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/park.hpp"
#include "nolimits/path_geometry.hpp"
#include "nolimits/terrain.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace nolimits {
engine::IntrusivePointer<engine::RefObject> PathMaterialSurface::load_resource(engine::JobState* job, PathMaterialVariant variant) {
    auto material = engine::Material::create();
    auto shader = engine::make_shader_program();
    if (variant == PathMaterialVariant::blank) {
        shader->extended_options |= 0x12;
        material->set_shader_program(shader);
        return engine::IntrusivePointer<engine::RefObject>(material.release_ownership());
    }
    std::string formatted;
    std::string source_text;
    shader->render_path = engine::RenderPath::standard;
    shader->set_color_from_standard_lighting();
    auto const options = shader->options;
    auto const extended_options = shader->extended_options;
    shader->options = options | engine::ShaderProgramOption::linear_shading;
    shader->extended_options = extended_options | 0x40;
    if (variant == PathMaterialVariant::decal) {
        shader->options = options | engine::ShaderProgramOption::no_depth_write | engine::ShaderProgramOption::polygon_offset |
                                    engine::ShaderProgramOption::linear_shading | engine::ShaderProgramOption::deferred_uses_program_depth_function;
        shader->extended_options = extended_options | 0x60;
        shader->depth_function = engine::CompareFunction::less_equal;
    }
    std::int32_t unit_index = 0;
    auto* unit = shader->tex_unit(0);
    unit->set_tc_gen_base();
    unit->set_map(texture_paths[0]);
    unit->internal_format = linear_diffuse_map != 0 ? engine::TextureColorSpace::linear_rgb : engine::TextureColorSpace::srgb;
    unit->texture_flags |= 0x100;
    if (compress_diffuse_map == 0) {
        unit->texture_flags |= 0x104;
    }
    auto const append_formatted = [&] { source_text.append(formatted.data(), formatted.size()); };
    if (linear_color_multiplier_red == 1.0f && linear_color_multiplier_green == 1.0f &&
        linear_color_multiplier_blue == 1.0f) {
        source_text.append("tmp0.rgb = tex0;\n");
    } else {
        engine::format_text(formatted, "tmp0.rgb = mul({%g,%g,%g,1}, tex0); tmp0.rgb = saturate(tmp0);\n",
                          static_cast<double>(linear_color_multiplier_red), static_cast<double>(linear_color_multiplier_green),
                          static_cast<double>(linear_color_multiplier_blue));
        append_formatted();
    }
    if (cloud_layer == 0) {
        source_text.append("result.rgb = tmp0;\n");
    } else {
        auto* cloud_unit = shader->add_tex_unit(&unit_index);
        cloud_unit->internal_format = engine::TextureColorSpace::srgb;
        cloud_unit->set_tc_gen_base();
        auto* const stage = cloud_unit->add_tc_mod_stage();
        stage->set_scale(cloud_layer_uv_scale, cloud_layer_uv_scale);
        {
            engine::FilePath const cloud_path("base:data/paths/DiffuseCloudGrayNormalized.png");
            cloud_unit->set_map(cloud_path);
        }
        auto const cloud_scale = cloud_layer_scale;
        auto const cloud_bias = cloud_layer_bias;
        if (cloud_scale == 1.0f) {
            source_text.append("tmp1.rgb = tex").append(std::to_string(unit_index)).append(";\n");
            if (cloud_bias == 0.0f) {
                source_text.append("result.rgb = mul(tmp1, tmp0);\n");
            } else {
                engine::format_text(formatted, "tmp1.rgb = add(tmp1, %f);\n", static_cast<double>(cloud_bias));
                append_formatted();
                source_text.append("tmp1.rgb = saturate(tmp1); result.rgb = mul(tmp1, tmp0);\n");
            }
        } else {
            engine::format_text(formatted, "tmp1.rgb = mul(tex%d, %f);\n", unit_index, static_cast<double>(cloud_scale));
            append_formatted();
            if (cloud_bias != 0.0f) {
                engine::format_text(formatted, "tmp1.rgb = add(tmp1, %f);\n", static_cast<double>(cloud_bias));
                append_formatted();
            }
            source_text.append("tmp1.rgb = saturate(tmp1); result.rgb = mul(tmp1, tmp0);\n");
        }
    }
    source_text.append("result.a = 1;\n");
    if (!texture_paths[1].text.empty()) {
        auto* normal_unit = shader->add_tex_unit(&unit_index);
        normal_unit->set_tc_gen_base();
        normal_unit->set_map(texture_paths[1]);
        if (bump_map != 0) {
            normal_unit->set_bump_height_gloss(bump_height);
        } else if (texture_paths[4].text.empty()) {
            normal_unit->set_bump_normal_gloss();
        } else {
            normal_unit->texture_flags |= 0x100;
            engine::TextureLoadOptions const height_options{
                .values = {0x02, 0x00, 0x00, 0x03, 0x00, 0x00, 0x04, 0x00, 0x00, 0x06, 0x01, static_cast<std::uint8_t>(normalize_height_map ? 6 : 4)}};
            std::array<engine::CombinedTextureSource, 2> sources;
            sources[0].path.assign(texture_paths[1]);
            sources[1].path.assign(texture_paths[4]);
            auto const flags = engine::TextureFlag::no_compress | engine::TextureFlag::mipmaps;
            {
                auto texture = engine::load_combined_texture(*job, 2, sources.data(), engine::PixelFormat::rgba8, &flags, &height_options);
                auto const handle = material->add_extra_texture(texture);
                normal_unit->set_texture_handle(static_cast<std::int32_t>(handle));
                normal_unit->set_bump_normal_with_parallax(parallax_scale);
            }
        }
        shader->set_color_from_bump_lighting();
        if (dx_normal_format) {
            normal_unit->texture_flags |= 0x80;
        }
    }
    auto const has_roughness_map = !texture_paths[2].text.empty();
    auto const has_occlusion_map = !texture_paths[3].text.empty();
    if (has_roughness_map || has_occlusion_map) {
        auto* mra_unit = shader->add_tex_unit(&unit_index);
        mra_unit->set_tc_gen_base();
        mra_unit->texture_flags |= 0x100;
        engine::FilePath roughness_path("base:data/textures/fx/black.png");
        engine::FilePath occlusion_path("base:data/textures/fx/black.png");
        if (has_roughness_map) {
            roughness_path.assign(texture_paths[2]);
            auto const scale = roughness_scale;
            auto const bias = roughness_bias;
            if (scale == 1.0f && bias == 0.0f) {
                source_text.append("roughness=tex").append(std::to_string(unit_index)).append(".x;\n");
            } else {
                if (scale == 1.0f) {
                    engine::format_text(formatted, "roughness = add(tex%d.x, %g);\n", unit_index, static_cast<double>(bias));
                } else if (bias == 0.0f) {
                    engine::format_text(formatted, "roughness = mul(tex%d.x, %g);\n", unit_index, static_cast<double>(scale));
                } else {
                    engine::format_text(formatted, "roughness = mad(tex%d.x, %g, %g);\n", unit_index, static_cast<double>(scale),
                                      static_cast<double>(bias));
                }
                append_formatted();
            }
            append_formatted();
            source_text.append("metallic = 0;\n");
            shader->options |= texture_paths[1].text.empty() ? engine::ShaderProgramOption::reflection : engine::ShaderProgramOption::bump_reflection;
        }
        if (has_occlusion_map) {
            occlusion_path.assign(texture_paths[3]);
            source_text.append("ambient=tex").append(std::to_string(unit_index)).append(".g;\n");
        }
        engine::TextureLoadOptions const mra_options{.values = {0x06, 0x00, 0x00, 0x06, 0x01, 0, 0, 0, 0, 0, 0, 0}};
        std::array<engine::CombinedTextureSource, 2> sources;
        sources[0].path.assign(roughness_path);
        sources[1].path.assign(occlusion_path);
        auto const flags = linear_mra_map == 0 ? engine::TextureFlag::srgb | engine::TextureFlag::mipmaps : engine::TextureFlag::mipmaps;
        {
            auto texture = engine::load_combined_texture(*job, 2, sources.data(), engine::PixelFormat::rgba8, &flags, &mra_options);
            auto const handle = material->add_extra_texture(texture);
            mra_unit->set_texture_handle(static_cast<std::int32_t>(handle));
        }
    }
    shader->shader_core = source_text;
    material->set_shader_program(shader);
    return engine::IntrusivePointer<engine::RefObject>(material.release_ownership());
}

engine::FilePath PathMaterialSurface::resolve_texture_path(engine::FilePath const& base_directory, std::string const& text) {
    engine::FilePath resolved;
    resolved.text = text;
    if (resolved.is_relative()) {
        resolved.assign(base_directory);
        resolved.append_component(text.c_str());
    }
    return resolved;
}

std::unique_ptr<engine::Properties> PathMaterialSurface::read_properties(engine::JobState& job, engine::FilePath const& path) {
    auto properties = std::make_unique<engine::Properties>();
    std::int32_t const flags = 0;
    if (!properties->load_without_fallback(job, path, flags)) {
        return nullptr;
    }
    if (!properties->get_text_by_name("displayname", display_name)) {
        return nullptr;
    }
    if (!properties->get_text_by_name("id", id)) {
        return nullptr;
    }
    auto base_directory = path;
    base_directory.reduce_to_directory();
    std::string text;
    if (!properties->get_text_by_name("diffusemap", text)) {
        return nullptr;
    }
    auto resolved = resolve_texture_path(base_directory, text);
    texture_paths[0].assign_moved(resolved);
    if (properties->get_text_by_name("preview", text)) {
        auto resolved_preview = resolve_texture_path(base_directory, text);
        preview_path.assign_moved(resolved_preview);
    }
    properties->get_bool_by_name("diffusemap_compress", compress_diffuse_map);
    if (properties->get_text_by_name("normalmap", text)) {
        auto resolved_normal = resolve_texture_path(base_directory, text);
        texture_paths[1].assign_moved(resolved_normal);
    } else if (properties->get_text_by_name("bumpmap", text)) {
        auto resolved_bump = resolve_texture_path(base_directory, text);
        texture_paths[1].assign_moved(resolved_bump);
        bump_map = true;
    }
    if (properties->get_text_by_name("aomap", text)) {
        auto resolved_occlusion = resolve_texture_path(base_directory, text);
        texture_paths[3].assign_moved(resolved_occlusion);
    }
    if (properties->get_text_by_name("heightmap", text)) {
        auto resolved_height = resolve_texture_path(base_directory, text);
        texture_paths[4].assign_moved(resolved_height);
        properties->get_float_by_name("parallaxscale", parallax_scale);
    }
    if (properties->get_text_by_name("roughnessmap", text)) {
        auto resolved_roughness = resolve_texture_path(base_directory, text);
        texture_paths[2].assign_moved(resolved_roughness);
    }
    properties->get_float_by_name("roughnessscale", roughness_scale);
    properties->get_float_by_name("roughnessbias", roughness_bias);
    auto multiplier = 0.0f;
    if (properties->get_float_by_name("lincolmul", multiplier)) {
        linear_color_multiplier_red = multiplier;
        linear_color_multiplier_green = multiplier;
        linear_color_multiplier_blue = multiplier;
    }
    properties->get_float_by_name("lincolmul_r", linear_color_multiplier_red);
    properties->get_float_by_name("lincolmul_g", linear_color_multiplier_green);
    properties->get_float_by_name("lincolmul_b", linear_color_multiplier_blue);
    if (properties->get_bool_by_name("cloudlayer", cloud_layer) && cloud_layer) {
        properties->get_float_by_name("cloudlayerscale", cloud_layer_scale);
        properties->get_float_by_name("cloudlayerbias", cloud_layer_bias);
        properties->get_float_by_name("cloudlayeruvscale", cloud_layer_uv_scale);
    }
    properties->get_bool_by_name("mra_map_linear", linear_mra_map);
    properties->get_bool_by_name("diffusemap_linear", linear_diffuse_map);
    return properties;
}
}
