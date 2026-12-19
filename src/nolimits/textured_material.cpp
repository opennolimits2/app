#include "nolimits/material_cache.hpp"

#include "engine/color.hpp"
#include "engine/engine_option.hpp"
#include "engine/engine_textures.hpp"
#include "engine/job_state.hpp"
#include "engine/locale_scope.hpp"
#include "engine/material.hpp"
#include "engine/material_shader.hpp"
#include "engine/render_targets.hpp"
#include "engine/shader_program.hpp"
#include "engine/text_format.hpp"
#include "engine/texture.hpp"
#include "engine/texture_creation.hpp"
#include "engine/texture_load_options.hpp"
#include "nolimits/settings.hpp"
#include "engine/renderer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>

namespace nolimits {
namespace {
constexpr std::uint32_t OPAQUE_BLACK_INDEX = 0xffffffff;
constexpr engine::TextureFlag base_texture_flags = engine::TextureFlag::srgb | engine::TextureFlag::srgb_scaling | engine::TextureFlag::mipmaps;
constexpr engine::TextureFlag without_capability_texture_flags = engine::TextureFlag::no_compress | engine::TextureFlag::mipmaps;
constexpr engine::TextureFlag capability_texture_flags = engine::TextureFlag::mipmaps;
constexpr engine::TextureFlag combined_texture_flags = engine::TextureFlag::translucent_alpha | engine::TextureFlag::mipmaps;
constexpr std::uint32_t request_high_resolution_flag = 0x10;
constexpr std::uint32_t request_texture_filter_flag = 0x40;
constexpr std::uint32_t request_adjust_option_flag = 0x2;
constexpr std::int32_t COMBINED_COLOR_SOURCE_COUNT = 2;
constexpr std::uint32_t workflow_extended_options = 0x40;
constexpr std::array<float, 6> FRESNEL_VARIABLES = {0.5f, 0.5f, 0.45f, 0.45f, 0.45f, 0.75f};
constexpr engine::TextureLoadOptions COLOR_MAP_LOAD_OPTIONS = {.values = {2, 0, 0, 3, 0, 0, 4, 0, 0, 6, 1, 1}};

struct CombinedLayout {
    engine::TextureLoadOptions options;
    engine::PixelFormat type;
    engine::TextureFlag flags;
    std::array<std::int32_t, 4> channels;
    std::uint32_t base;
};

CombinedLayout combined_layout(std::uint32_t count, bool uses_color_map, std::uint32_t base, std::uint32_t capability) {
    auto const r8_rg8_texture_flags = capability != 0 ? capability_texture_flags : without_capability_texture_flags;
    switch (count) {
    case 1:
        if (!uses_color_map) {
            return {.options = {.values = {6, 0, 0, 6, 0, 0, 6, 0, 0, 0, 0, 0}},
                    .type = engine::PixelFormat::luminance8,
                    .flags = without_capability_texture_flags,
                    .channels = {0, -1, -1, -1},
                    .base = 0};
        }
        return {.options = {.values = {6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
                .type = engine::PixelFormat::r8,
                .flags = r8_rg8_texture_flags,
                .channels = {0, -1, -1, -1},
                .base = 0};
    case 2:
        if (!uses_color_map) {
            return {.options = {.values = {6, 0, 0, 6, 0, 0, 6, 0, 0, 6, 1, 0}},
                    .type = engine::PixelFormat::luminance8_alpha8,
                    .flags = without_capability_texture_flags,
                    .channels = {0, 3, -1, -1},
                    .base = 0};
        }
        return {.options = {.values = {6, 0, 0, 6, 1, 0, 0, 0, 0, 0, 0, 0}},
                .type = engine::PixelFormat::rg8,
                .flags = r8_rg8_texture_flags,
                .channels = {0, 1, -1, -1},
                .base = 0};
    case 3:
        if (base != 0) {
            return {.options = {.values = {6, 1, 0, 6, 2, 0, 0, 0, 0, 6, 0, 0}},
                    .type = engine::PixelFormat::rgba8,
                    .flags = combined_texture_flags,
                    .channels = {3, 0, 1, -1},
                    .base = 3};
        }
        return {.options = {.values = {6, 0, 0, 6, 1, 0, 6, 2, 0, 1, 0, 0}},
                .type = engine::PixelFormat::rgbx8,
                .flags = capability_texture_flags,
                .channels = {0, 1, 2, -1},
                .base = base};
    default:
        if (base != 0) {
            return {.options = {.values = {6, 1, 0, 6, 2, 0, 6, 3, 0, 6, 0, 0}},
                    .type = engine::PixelFormat::rgba8,
                    .flags = combined_texture_flags,
                    .channels = {3, 0, 1, 2},
                    .base = 3};
        }
        return {.options = {.values = {6, 0, 0, 6, 1, 0, 6, 2, 0, 6, 3, 0}},
                .type = engine::PixelFormat::rgba8,
                .flags = combined_texture_flags,
                .channels = {0, 1, 2, 3},
                .base = base};
    }
}
}

engine::IntrusivePointer<engine::RefObject> textured_material(void* material_loader, std::uint32_t surface_type, TexturedMaterialRequest& request,
                                                      std::shared_ptr<engine::Texture> fallback) {
    auto& job = *static_cast<engine::JobState*>(material_loader);
    auto const roughness_map = request.roughness_map;
    auto const color_multiply = request.color_multiply;
    auto const flags = request.flags;
    auto const pbr_workflow = request.pbr_workflow;
    auto const uses_color_map = request.uses_color_map;
    engine::PackedColor color{static_cast<std::uint32_t>(request.color)};
    auto const present = [&](MaterialTextureSlot slot) { return !request.texture(slot).text.empty(); };
    if (!pbr_workflow && present(MaterialTextureSlot::specular)) {
        auto const adjusted = surface_type == 9 ? 10u : surface_type;
        auto mapped = adjusted != 10 ? adjusted : 11u;
        if (adjusted == 7) {
            mapped = 8;
        }
        if (adjusted == 0) {
            mapped = 1;
        }
        surface_type = (flags & request_adjust_option_flag) == 0 ? adjusted : mapped;
    }
    engine::IntrusivePointer<engine::RefObject> result;
    {
        auto fresh = colored_material(nullptr, surface_type, OPAQUE_BLACK_INDEX);
        result.reset(static_cast<engine::RefObject*>(fresh.release_ownership()));
    }
    auto* const material = static_cast<engine::Material*>(result.get());
    auto const core_profile_set = engine::core_profile_context();
    std::shared_ptr<engine::Texture> constant_texture;
    std::shared_ptr<engine::Texture> diffuse_texture;
    std::shared_ptr<engine::Texture> bump_texture;
    std::shared_ptr<engine::Texture> combined_texture;
    auto const renderer_capability = engine::Renderer::instance()->get_boolean(engine::RendererBoolean::red_green_textures);
    auto texture_flags = base_texture_flags;
    if ((flags & request_texture_filter_flag) != 0) {
        texture_flags |= engine::TextureFlag::anisotropic_filter;
    }
    if ((flags & request_high_resolution_flag) != 0 && settings()->texture_resolution == TextureResolution::high) {
        texture_flags |= engine::TextureFlag::no_compress;
    }
    std::int32_t smoothness_channel = -1;
    std::int32_t specular_channel = -1;
    std::int32_t opacity_channel = -1;
    std::int32_t ambient_channel = -1;
    std::int32_t metallic_channel = -1;
    auto const combine = (present(MaterialTextureSlot::metallic) && pbr_workflow) || (present(MaterialTextureSlot::smoothness) && pbr_workflow) ||
                         (present(MaterialTextureSlot::specular) && !pbr_workflow) || present(MaterialTextureSlot::opacity) ||
                         present(MaterialTextureSlot::ambient);
    if (combine) {
        std::array<engine::CombinedTextureSource, 4> sources;
        auto no_smoothness_source = true;
        auto no_specular_source = true;
        std::uint32_t base = 0;
        if (pbr_workflow) {
            if (present(MaterialTextureSlot::smoothness)) {
                sources[0].path.assign(request.texture(MaterialTextureSlot::smoothness));
                sources[0].expression = request.names[0];
                no_smoothness_source = false;
                base = 1;
            }
        } else {
            if (present(MaterialTextureSlot::specular)) {
                sources[0].path.assign(request.texture(MaterialTextureSlot::specular));
                no_specular_source = false;
                base = 1;
            }
        }
        std::uint32_t count = base;
        std::int32_t opacity_index = -1;
        std::int32_t metallic_index = -1;
        std::int32_t ambient_index = -1;
        if (present(MaterialTextureSlot::opacity)) {
            sources[count].path.assign(request.texture(MaterialTextureSlot::opacity));
            opacity_index = static_cast<std::int32_t>(count);
            ++count;
        }
        if (pbr_workflow && present(MaterialTextureSlot::metallic)) {
            sources[count].path.assign(request.texture(MaterialTextureSlot::metallic));
            sources[count].expression = request.names[2];
            metallic_index = static_cast<std::int32_t>(count);
            ++count;
        }
        if (present(MaterialTextureSlot::ambient)) {
            sources[count].path.assign(request.texture(MaterialTextureSlot::ambient));
            ambient_index = static_cast<std::int32_t>(count);
            ++count;
        }
        if (count != 0) {
            auto layout = combined_layout(count, uses_color_map, base, renderer_capability);
            auto layout_flags = layout.flags;
            combined_texture = engine::load_combined_texture(job, static_cast<std::int32_t>(count), sources.data(), layout.type, &layout_flags,
                                                           &layout.options);
            smoothness_channel = no_smoothness_source ? -1 : static_cast<std::int32_t>(layout.base);
            metallic_channel = metallic_index == -1 ? -1 : layout.channels[static_cast<std::size_t>(metallic_index)];
            specular_channel = no_specular_source ? -1 : layout.channels[0];
            opacity_channel = opacity_index == -1 ? -1 : layout.channels[static_cast<std::size_t>(opacity_index)];
            ambient_channel = ambient_index == -1 ? -1 : layout.channels[static_cast<std::size_t>(ambient_index)];
        }
    }
    if (present(MaterialTextureSlot::diffuse)) {
        auto& path = request.texture(MaterialTextureSlot::diffuse);
        auto load_flags = texture_flags;
        if (uses_color_map && present(MaterialTextureSlot::color)) {
            std::array<engine::CombinedTextureSource, 2> sources;
            engine::TextureLoadOptions options = COLOR_MAP_LOAD_OPTIONS;
            sources[0].path.assign(path);
            sources[1].path.assign(request.texture(MaterialTextureSlot::color));
            sources[1].expression = request.names[1];
            diffuse_texture = engine::load_combined_texture(job, COMBINED_COLOR_SOURCE_COUNT, sources.data(), engine::PixelFormat::rgba8, &load_flags, &options);
        } else {
            diffuse_texture = engine::load_texture(job, path, engine::PixelFormat::rgba8, &load_flags, nullptr);
        }
    }
    auto bump_with_core_profile = false;
    auto bump_without_core_profile = false;
    if (present(MaterialTextureSlot::normal)) {
        auto bump_flags = core_profile_set ? capability_texture_flags : without_capability_texture_flags;
        auto const format = core_profile_set ? engine::PixelFormat::rg8 : engine::PixelFormat::luminance8_alpha8;
        auto const options = request.parameter != 0.0f ? engine::BumpTextureOption::scaled : engine::BumpTextureOption{};
        bump_texture = engine::load_bump_texture(job, request.texture(MaterialTextureSlot::normal), options, format, &bump_flags, request.parameter);
        bump_without_core_profile = !core_profile_set;
        bump_with_core_profile = core_profile_set;
    }
    if (uses_color_map && fallback == nullptr) {
        color.set_alpha(0xff);
        std::shared_ptr<engine::Texture> created;
        if (present(MaterialTextureSlot::signed_add)) {
            auto load_flags = texture_flags;
            created = engine::load_colored_texture(job, color.channels, request.texture(MaterialTextureSlot::signed_add), &load_flags, 0);
        } else {
            created = engine::create_constant_color_texture(color.channels, true);
        }
        constant_texture = created;
        fallback = created;
    }
    auto program = engine::make_shader_program();
    program->options |= engine::ShaderProgramOption::linear_shading;
    bool specular_program = true;
    if (pbr_workflow) {
        program->options |= engine::ShaderProgramOption::linear_shading | engine::ShaderProgramOption::pbr_metallic_workflow;
        program->extended_options |= workflow_extended_options;
    } else {
        specular_program = surface_type != 9 && surface_type != 6;
    }
    std::int32_t diffuse_unit = -1;
    std::int32_t bump_unit = -1;
    std::int32_t combined_unit = -1;
    std::int32_t fallback_unit = -1;
    auto const attach_texture = [&](std::shared_ptr<engine::Texture> const& texture, engine::TexUnit& unit) {
        auto const handle = material->add_extra_texture(texture);
        unit.set_texture_handle(static_cast<std::int32_t>(handle));
    };
    if (diffuse_texture != nullptr) {
        auto* const unit = program->add_tex_unit(&diffuse_unit);
        unit->set_tc_gen_base();
        attach_texture(diffuse_texture, *unit);
    }
    if (combined_texture != nullptr) {
        auto* const unit = program->add_tex_unit(&combined_unit);
        unit->set_tc_gen_base();
        attach_texture(combined_texture, *unit);
    }
    if (bump_texture != nullptr) {
        auto* const unit = program->add_tex_unit(&bump_unit);
        unit->set_bump_normal_gloss();
        unit->set_tc_gen_base();
        attach_texture(bump_texture, *unit);
        if (bump_with_core_profile || bump_without_core_profile) {
            unit->normal_map_channels = bump_with_core_profile ? engine::NormalMapChannels::red_green : engine::NormalMapChannels::red_alpha;
        }
        program->set_color_from_bump_lighting();
    } else {
        program->set_color_from_standard_lighting();
    }
    if (fallback != nullptr) {
        auto* const unit = program->add_tex_unit(&fallback_unit);
        if (constant_texture != nullptr) {
            unit->set_tc_gen_base();
        } else {
            unit->set_tc_gen_lightmap_coord();
        }
        attach_texture(fallback, *unit);
    }
    auto& core = program->shader_core;
    core.clear();
    std::array<char, 0x100> buffer;
    if (!request.ignore_diffuse_map && diffuse_unit != -1) {
        std::snprintf(buffer.data(), buffer.size(), "tmp0 = tex%d;\n", diffuse_unit);
        core.append(buffer.data());
    } else {
        std::string text;
        engine::Vector4<float> fractions;
        request.default_diffuse_color.linear_fractions(fractions);
        engine::format_text(text, "tmp0 = {%g, %g, %g, 1};\n", static_cast<double>(fractions.x), static_cast<double>(fractions.y),
                          static_cast<double>(fractions.z));
        core.append(text.data(), text.size());
    }
    if (uses_color_map && fallback_unit != -1) {
        std::snprintf(buffer.data(), buffer.size(), "tmp1 = tex%d;\n", fallback_unit);
        core.append(buffer.data());
        if (!pbr_workflow) {
            core.append("tmp0.a = mul(tmp0.a, tmp0.a);\n");
        }
        char const* blend = nullptr;
        if (color_multiply) {
            core.append("tmp2.rgb = mul(tmp0, tmp1);\n");
            blend = !request.blend_color_only ? "tmp0.rgb = lerp(tmp0.a, tmp0, tmp2);\n" : "tmp0.rgb = tmp2;\n";
        } else {
            blend = !request.blend_color_only ? "tmp0.rgb = lerp(tmp0.a, tmp0, tmp1);\n" : "tmp0.rgb = tmp1;\n";
        }
        core.append(blend);
    }
    core.append("result.rgb = tmp0;\n");
    if (opacity_channel != -1 && combined_unit != -1) {
        std::snprintf(buffer.data(), buffer.size(), "result.a = tex%d.%c;\n", combined_unit, "xyzw"[opacity_channel]);
        core.append(buffer.data());
        program->set_cutout(0.5f);
    } else {
        core.append("result.a = 1;\n");
    }
    if (ambient_channel != -1 && combined_unit != -1) {
        std::snprintf(buffer.data(), buffer.size(), "ambient = tex%d.%c;\n", combined_unit, "xyzw"[ambient_channel]);
        core.append(buffer.data());
    }
    if (pbr_workflow) {
        if (metallic_channel != -1 && combined_unit != -1) {
            std::snprintf(buffer.data(), buffer.size(), "metallic = tex%d.%c;\n", combined_unit, "xyzw"[metallic_channel]);
            core.append(buffer.data());
        } else if (request.default_metallic == 0.0f) {
            core.append("metallic = 0;");
        } else {
            std::string text;
            engine::ClassicLocaleScope locale;
            engine::format_text(text, "metallic = %g;", static_cast<double>(request.default_metallic));
            core.append(text.data(), text.size());
        }
        if (smoothness_channel != -1 && combined_unit != -1) {
            auto const* format = !roughness_map ? "smoothness = tex%d.%c;\n" : "roughness = tex%d.%c;\n";
            std::snprintf(buffer.data(), buffer.size(), format, combined_unit, "xyzw"[smoothness_channel]);
            core.append(buffer.data());
        } else if (request.default_smoothness == 0.0f) {
            core.append("smoothness = 0;");
        } else {
            std::string text;
            engine::ClassicLocaleScope locale;
            engine::format_text(text, "smoothness = %g;", static_cast<double>(request.default_smoothness));
            core.append(text.data(), text.size());
        }
    } else if (specular_channel != -1 && combined_unit != -1) {
        std::snprintf(buffer.data(), buffer.size(), "specular.rgb = mul(specular, tex%d.%c);\n", combined_unit, "xyzw"[specular_channel]);
        core.append(buffer.data());
    }
    if (specular_program) {
        program->options |= bump_texture == nullptr ? engine::ShaderProgramOption::reflection : engine::ShaderProgramOption::bump_reflection;
        if (!pbr_workflow) {
            program->fresnel_variable = surface_type <= 5 ? FRESNEL_VARIABLES[surface_type] : 0.45f;
            program->fresnel_constant = -0.05f;
            program->options |= engine::ShaderProgramOption::reflection_affected_by_specular;
        }
    }
    material->set_shader_program(program);
    apply_material_option_flags(*material, flags);
    return result;
}
}
