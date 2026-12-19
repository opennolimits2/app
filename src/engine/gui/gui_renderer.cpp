#include "engine/allege.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine_creation_parameters.hpp"
#include "engine/exposure.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_material_pass.hpp"
#include "engine/gui/gui_window_draw.hpp"
#include "engine/gui/texture_glyph_font.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/material_shader.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/shader_program.hpp"
#include "engine/vector.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>

namespace engine::gui {

namespace {

constexpr auto plain_vertex_flags = DynamicVertexFlag::position | DynamicVertexFlag::packed_color | DynamicVertexFlag::first_texcoord_two;
constexpr auto overlay_vertex_flags = DynamicVertexFlag::position | DynamicVertexFlag::float_color | DynamicVertexFlag::first_texcoord_two;
constexpr std::uint16_t material_pass_end_state = 0x203;
constexpr auto glyph_program_options = ShaderProgramOption::no_fog | ShaderProgramOption::non_solid | ShaderProgramOption::no_shadow_receive |
                                       ShaderProgramOption::no_shadow_cast | ShaderProgramOption::no_pixel_clip | ShaderProgramOption::no_depth_write |
                                       ShaderProgramOption::linear_shading;
constexpr auto glyph_transparency_program_options = glyph_program_options | ShaderProgramOption::linear_rgb_to_gamma;
constexpr auto glyph_linear_shader_flags = ShaderFlag::screen_space | ShaderFlag::float_color;
constexpr float SMALLEST_EXPOSURE = 0x1p-22f;

}

DynamicDraw* begin_gui_material_pass(GuiMaterialPass* pass, RendererContext* context, std::uint32_t inverted_overlay, void* font) {
    pass->state = material_pass_end_state;
    pass->packed_color_mode = static_cast<std::uint8_t>(inverted_overlay);
    return pass->update(context, nullptr, font);
}

DynamicDraw* GuiMaterialPass::update(RendererContext* context, DynamicDraw* draw, void* font) {
    auto* const glyph_font = static_cast<TextureGlyphFont*>(font);
    auto const mode = packed_color_mode;
    if (state != mode) {
        auto& slot = glyph_shaders[mode];
        if (slot == nullptr) {
            {
                JobState job;
                auto const material = Material::create();
                auto program = make_shader_program();
                program->options |= glyph_program_options;
                auto shader_flags = ShaderFlag::screen_space;
                if (mode == 0) {
                    program->render_path = RenderPath::forward;
                    program->options |= glyph_transparency_program_options;
                    program->set_transparency();
                    shader_flags = glyph_linear_shader_flags;
                } else if (mode == 2) {
                    program->render_path = RenderPath::diffuse_decal;
                    program->set_fade();
                } else {
                    program->render_path = RenderPath::post_fx;
                    program->set_depth_function_always();
                    program->set_transparency();
                }
                program->set_color_from_vertex();
                program->set_alpha_from_vertex();
                auto* const unit = program->tex_unit(0);
                unit->set_engine_texture(GLOBAL_TEXTURE_SLOT);
                unit->set_tc_gen_base();
                program->shader_core.assign("result.rgb = color; result.a = mul(tex0.r, color.a);");
                material->set_shader_program(program);
                FilePath const directory;
                slot = create_material_shader(job, material.get(), directory, nullptr, &shader_flags, 0);
            }
            if (slot == nullptr) {
                return nullptr;
            }
        }
        state = mode;
        if (draw != nullptr) {
            end_dynamic_draw(draw);
        }
        auto const vertex_flags = packed_color_mode != 0 ? plain_vertex_flags : overlay_vertex_flags;
        draw = begin_dynamic_draw(context, slot.get(), &vertex_flags);
    }
    if (draw == nullptr) {
        return nullptr;
    }
    set_global_texture(GLOBAL_TEXTURE_SLOT, glyph_font->texture);
    return draw;
}

void end_gui_material_pass(void* material) {
    release_global_textures(GLOBAL_TEXTURE_SLOT, 1);
    static_cast<GuiMaterialPass*>(material)->state = material_pass_end_state;
}

void GuiMaterialPass::set_color(DynamicDraw* draw, std::uint32_t color) const {
    if (packed_color_mode != 0) {
        draw->packed_color = color;
        draw->current_color_type = VertexColorFormat::packed;
        return;
    }
    auto const exposure = exposure_value();
    auto const inverse_exposure = 1.0f / exposure;
    auto const color_scale = !(exposure >= SMALLEST_EXPOSURE) ? exposure : inverse_exposure;
    PackedColor const packed{.channels = color};
    Vector4<float> fractions;
    packed.linear_fractions(fractions);
    auto const blue = color_scale * fractions.z;
    auto const red = fractions.x * color_scale;
    auto const green = fractions.y * color_scale;
    draw->float_color = {.x = red, .y = green, .z = blue, .w = fractions.w};
    draw->current_color_type = VertexColorFormat::floating_point;
}

void GuiRenderer::set_draw_mode(DrawMode mode, std::uint8_t alpha, void* font) {
    if (draw_mode != mode) {
        if (dynamic_draw != nullptr) {
            if (draw_mode == DrawMode::material) {
                end_gui_material_pass(gui_material_pass());
            }
            if (dynamic_draw != nullptr) {
                end_dynamic_draw(dynamic_draw);
                dynamic_draw = nullptr;
            }
        }
        draw_mode = mode;
    }
    auto const overlay = overlay_requested;
    auto const* const materials = overlay ? &data->materials[!overlay_pass ? 1 : 2] : &data->materials[0];
    auto* draw = dynamic_draw;
    if (draw == nullptr) {
        ASSERT(context != nullptr);
        auto const vertex_flags = overlay == 0 ? plain_vertex_flags : overlay_vertex_flags;
        if (mode == DrawMode::blended) {
            draw = begin_dynamic_draw(context, materials->blended.get(), &vertex_flags);
        } else if (mode == DrawMode::video) {
            draw = begin_dynamic_draw(context, materials->video.get(), &vertex_flags);
        } else if (mode != DrawMode::material) {
            draw = begin_dynamic_draw(context, materials->opaque.get(), &vertex_flags);
        } else {
            ASSERT(font != nullptr);
            draw = begin_gui_material_pass(static_cast<GuiMaterialPass*>(gui_material_pass()), context, static_cast<std::uint32_t>(overlay) ^ 1u,
                                           font);
        }
        dynamic_draw = draw;
        if (draw_mode == DrawMode::material) {
            return;
        }
    } else if (mode == DrawMode::material) {
        ASSERT(font != nullptr);
        draw = static_cast<GuiMaterialPass*>(gui_material_pass())->update(context, draw, font);
        dynamic_draw = draw;
        return;
    }
    if (overlay_requested) {
        auto const exposure = exposure_value();
        auto const inverse_exposure = 1.0f / exposure;
        auto const color_scale = !(exposure >= SMALLEST_EXPOSURE) ? exposure : inverse_exposure;
        auto const alpha_fraction = static_cast<float>(alpha) / 255.0f;
        auto const limited_fraction = std::fmin(alpha_fraction, 1.0f);
        auto const alpha_value = alpha_fraction > 0.0f ? limited_fraction : 0.0f;
        draw->float_color = {.x = color_scale, .y = color_scale, .z = color_scale, .w = alpha_value};
        draw->current_color_type = VertexColorFormat::floating_point;
        return;
    }
    draw->packed_color = 0x00ffffff | (static_cast<std::uint32_t>(alpha) << 24);
    draw->current_color_type = VertexColorFormat::packed;
}

void* gui_material_pass() {
    return engine_shared_object().get();
}

}
