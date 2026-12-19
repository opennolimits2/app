#include "nolimits/editor_grid_renderer.hpp"

#include "engine/allege.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_material_pass.hpp"
#include "engine/gui/texture_glyph.hpp"
#include "engine/gui/texture_glyph_font.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/program_environment.hpp"
#include "engine/projection.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shader_program.hpp"
#include "engine/utf8_decoder.hpp"
#include "engine/view_state.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/user_interface.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace nolimits {
namespace {
constexpr auto grid_vertex_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::packed_color;

constexpr auto grid_program_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                      engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                      engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write |
                                      engine::ShaderProgramOption::linear_shading;

constexpr std::array<std::uint32_t, 3> DEFAULT_LEVEL_COLORS = {0x32ffffffu, 0x64ffffffu, 0x96ffffffu};

constexpr double MINIMUM_UNIT_SCALE = 0x1p-22;

constexpr float MINIMUM_PIXEL_SPACING = 5.0f;

constexpr double FADE_BEGIN = 5.0;

constexpr double FADE_END = 48.0;

constexpr double FADE_LENGTH = 43.0;

constexpr std::uint8_t MINIMUM_VISIBLE_ALPHA = 2;
}

EditorGridRenderer::EditorGridRenderer() {
    engine::JobState job;
    auto const material = engine::Material::create();
    auto const program = engine::make_shader_program();
    program->render_path = engine::RenderPath::post_fx;
    program->options |= grid_program_options;
    program->set_depth_function_always();
    program->set_color_from_vertex();
    program->set_alpha_from_vertex();
    program->set_fade();
    material->set_shader_program(program);
    {
        engine::FilePath const directory{};
        auto flags = engine::ShaderFlag::screen_space;
        shader = engine::create_material_shader(job, material.get(), directory, nullptr, &flags, 0);
    }
    level_colors = DEFAULT_LEVEL_COLORS;
    shadow_color = 0xff000000u;
    text_color = 0xffffffffu;
    engine::Renderer::instance()->get_vector(engine::RendererVector::pixel_center_offset, half_texel_offset.data());
    axis_font = load_glyph_font("editoraxis", 0.0f);
}

void EditorGridRenderer::configure(float new_zoom, double new_unit_scale) {
    zoom = new_zoom;
    unit_scale = new_unit_scale;
    spacing_scale = 0;
    if (new_unit_scale < MINIMUM_UNIT_SCALE) {
        return;
    }
    auto decades = std::ceil(std::log10(static_cast<double>(MINIMUM_PIXEL_SPACING / new_zoom) / new_unit_scale));
    if (decades < 0.0) {
        decades = 0.0;
    }
    spacing_scale = new_unit_scale * std::pow(10.0, decades);
}

void EditorGridRenderer::begin(engine::RendererContext* context) {
    ASSERT(draw == nullptr);
    if (shader == nullptr) {
        return;
    }
    auto flags = grid_vertex_flags;
    draw = engine::begin_dynamic_draw(context, shader.get(), &flags);
    draw->begin_primitives(engine::DynamicPrimitiveType::lines);
}

void EditorGridRenderer::add_line(std::uint32_t color, float from_x, float from_y, float from_z, float to_x, float to_y, float to_z) {
    if (draw == nullptr) {
        return;
    }
    auto* const vertices = reinterpret_cast<engine::ColoredVertex*>(draw->advance_primitive());
    vertices[0] = {.position = {.x = from_x, .y = from_y, .z = from_z}, .color = color};
    vertices[1] = {.position = {.x = to_x, .y = to_y, .z = to_z}, .color = color};
}

void EditorGridRenderer::end() {
    if (draw == nullptr) {
        return;
    }
    draw->end_primitives();
    if (draw == nullptr) {
        return;
    }
    engine::end_dynamic_draw(draw);
    draw = nullptr;
}

EditorGridRenderer::Level EditorGridRenderer::level_spacing(std::int32_t level) const {
    auto const level_color = level_colors[static_cast<std::size_t>(level)];
    Level result = {.spacing = std::pow(10.0, static_cast<double>(level)) * spacing_scale, .color = {.channels = level_color}};
    if (level == 0) {
        auto const pixels = spacing_scale * static_cast<double>(zoom);
        if (pixels < FADE_END) {
            if (pixels > FADE_BEGIN) {
                auto const fade = static_cast<float>((pixels - FADE_BEGIN) / FADE_LENGTH);
                auto const alpha = static_cast<float>(level_color >> 24u);
                auto const scaled = alpha * fade;
                result.color.set_alpha_fraction(scaled / 255.0f);
            } else {
                result.color.set_alpha(0);
            }
        }
    }
    result.visible = result.spacing > 0.0 && static_cast<std::uint8_t>(result.color.channels >> 24u) > MINIMUM_VISIBLE_ALPHA;
    return result;
}

namespace {
constexpr std::uint32_t INVERTED_OVERLAY = 1;

constexpr double LABEL_MARGIN_SCALE = 0.2;

constexpr double LABEL_SHADOW_SCALE = 0.08;

constexpr float HALF = 0.5f;

constexpr float NEGATIVE_HALF = -0.5f;

constexpr engine::Vector3<float> RIGHT_AXIS = {.x = 1.0f, .y = 0.0f, .z = 0.0f};

constexpr engine::Vector3<float> UP_AXIS = {.x = 0.0f, .y = 1.0f, .z = 0.0f};

constexpr engine::Vector2<float> FLAT_THIRD_AND_FOURTH_TEXCOORD = {.x = 0.0f, .y = 1.0f};

constexpr std::uint32_t maximum_axis_code = 4;

struct AxisLabels {
    char const* left;
    char const* right;
    char const* bottom;
    char const* top;
};

constexpr std::array<AxisLabels, 5> AXIS_LABELS = {{
    {.left = "-x", .right = "+x", .bottom = "-z", .top = "+z"},
    {.left = "-z", .right = "+z", .bottom = "+y", .top = "-y"},
    {.left = "+z", .right = "-z", .bottom = "+y", .top = "-y"},
    {.left = "+x", .right = "-x", .bottom = "+y", .top = "-y"},
    {.left = "-x", .right = "+x", .bottom = "+y", .top = "-y"},
}};

float half_extent(std::int32_t extent) {
    auto const adjusted = extent < 0 ? extent + 1 : extent;
    return static_cast<float>(adjusted >> 1);
}

void emit_corner(engine::DynamicDraw* target, engine::Vector2<float> const& texcoord, engine::Vector3<float> const& corner) {
    target->first_texcoord = {texcoord.x, texcoord.y, FLAT_THIRD_AND_FOURTH_TEXCOORD.x, FLAT_THIRD_AND_FOURTH_TEXCOORD.y};
    target->vertex_at(&corner.x);
}

void emit_glyph_quad(engine::DynamicDraw* target, engine::gui::TextureGlyph const* glyph, engine::Vector3<float> const& first,
                     engine::Vector3<float> const& second, engine::Vector3<float> const& third, engine::Vector3<float> const& fourth) {
    emit_corner(target, glyph->texcoord_start, first);
    emit_corner(target, {.x = glyph->texcoord_start.x, .y = glyph->texcoord_end.y}, second);
    emit_corner(target, glyph->texcoord_end, third);
    emit_corner(target, {.x = glyph->texcoord_end.x, .y = glyph->texcoord_start.y}, fourth);
}

void draw_label_pair(EditorGridRenderer const* grid, engine::RendererContext* context, char const* text, engine::Matrix4x4<float> const* inverse_projection,
                     float depth, float x, float y, float shadow_offset) {
    grid->draw_axis_label(context, grid->shadow_color, text, inverse_projection, depth, x + shadow_offset, y - shadow_offset);
    grid->draw_axis_label(context, grid->text_color, text, inverse_projection, depth, x, y);
}
}

void EditorGridRenderer::draw_left_label(engine::RendererContext* context, char const* text, engine::Matrix4x4<float> const* inverse_projection, float depth,
                                         std::array<std::int32_t, 2> const* size) const {
    auto const line_height = axis_font->line_height;
    auto const wide_line_height = static_cast<double>(line_height);
    auto const margin = static_cast<float>(wide_line_height * LABEL_MARGIN_SCALE);
    auto const vertical_center = half_extent((*size)[1]);
    auto const y = line_height * HALF + vertical_center;
    auto const shadow_offset = static_cast<float>(wide_line_height * LABEL_SHADOW_SCALE);
    draw_label_pair(this, context, text, inverse_projection, depth, margin, y, shadow_offset);
}

void EditorGridRenderer::draw_right_label(engine::RendererContext* context, char const* text, engine::Matrix4x4<float> const* inverse_projection, float depth,
                                          std::array<std::int32_t, 2> const* size) const {
    auto const* const font = axis_font.get();
    auto const wide_line_height = static_cast<double>(font->line_height);
    auto const margin = static_cast<float>(wide_line_height * LABEL_MARGIN_SCALE);
    auto const right_edge = static_cast<float>((*size)[0]);
    auto const text_width = font->text_width(text);
    auto const remaining = right_edge - text_width;
    auto const x = remaining - margin;
    auto const vertical_center = half_extent((*size)[1]);
    auto const y = font->line_height * HALF + vertical_center;
    auto const shadow_offset = static_cast<float>(wide_line_height * LABEL_SHADOW_SCALE);
    draw_label_pair(this, context, text, inverse_projection, depth, x, y, shadow_offset);
}

void EditorGridRenderer::draw_bottom_label(engine::RendererContext* context, char const* text, engine::Matrix4x4<float> const* inverse_projection, float depth,
                                           std::array<std::int32_t, 2> const* size) const {
    auto const* const font = axis_font.get();
    auto const wide_line_height = static_cast<double>(font->line_height);
    auto const margin = static_cast<float>(wide_line_height * LABEL_MARGIN_SCALE);
    auto const horizontal_center = half_extent((*size)[0]);
    auto const text_width = font->text_width(text);
    auto const x = text_width * NEGATIVE_HALF + horizontal_center;
    auto const bottom_edge = static_cast<float>((*size)[1]);
    auto const raised = bottom_edge - margin;
    auto const y = font->line_height * 0.3f + raised;
    auto const shadow_offset = static_cast<float>(wide_line_height * LABEL_SHADOW_SCALE);
    draw_label_pair(this, context, text, inverse_projection, depth, x, y, shadow_offset);
}

void EditorGridRenderer::draw_top_label(engine::RendererContext* context, char const* text, engine::Matrix4x4<float> const* inverse_projection, float depth,
                                        std::array<std::int32_t, 2> const* size) const {
    auto const* const font = axis_font.get();
    auto const wide_line_height = static_cast<double>(font->line_height);
    auto const margin = static_cast<float>(wide_line_height * LABEL_MARGIN_SCALE);
    auto const horizontal_center = half_extent((*size)[0]);
    auto const text_width = font->text_width(text);
    auto const x = text_width * NEGATIVE_HALF + horizontal_center;
    auto const y = font->line_height + margin;
    auto const shadow_offset = static_cast<float>(wide_line_height * LABEL_SHADOW_SCALE);
    draw_label_pair(this, context, text, inverse_projection, depth, x, y, shadow_offset);
}

void EditorGridRenderer::draw_origin_marker(engine::RendererContext* context, engine::Matrix4x3rm<float> const* view, float x, float y, float z) const {
    auto* const font = axis_font.get();
    if (font == nullptr) {
        return;
    }
    auto* const pass = static_cast<engine::gui::GuiMaterialPass*>(engine::gui::gui_material_pass());
    auto* const target = engine::gui::begin_gui_material_pass(pass, context, INVERTED_OVERLAY, font);
    pass->set_color(target, 0xffffffff);
    auto* const glyph = font->find_glyph(0x4f);
    if (glyph != nullptr) {
        auto rotation = *view;
        rotation.rows[0][3] = 0.0f;
        rotation.rows[1][3] = 0.0f;
        rotation.rows[2][3] = 0.0f;
        auto inverse = rotation;
        auto const source = rotation;
        source.invert_similarity_into(inverse);
        auto const world_right = inverse.rotate_vector(RIGHT_AXIS);
        auto const world_up = inverse.rotate_vector(UP_AXIS);
        auto const inverse_zoom = 1.0f / zoom;
        engine::Vector3<float> const right = {.x = world_right.x * inverse_zoom, .y = world_right.y * inverse_zoom, .z = world_right.z * inverse_zoom};
        engine::Vector3<float> const up = {.x = world_up.x * inverse_zoom, .y = world_up.y * inverse_zoom, .z = world_up.z * inverse_zoom};
        auto const half_width = glyph->width * HALF;
        auto const left_shift_x = right.x * half_width;
        auto const left_shift_y = right.y * half_width;
        auto const left_shift_z = right.z * half_width;
        auto const left_x = x - left_shift_x;
        auto const left_y = y - left_shift_y;
        auto const left_z = z - left_shift_z;
        auto const half_height = glyph->height * HALF;
        auto const top_shift_x = up.x * half_height;
        auto const top_shift_y = up.y * half_height;
        auto const top_shift_z = up.z * half_height;
        auto const top_x = left_x + top_shift_x;
        auto const top_y = left_y + top_shift_y;
        auto const top_z = left_z + top_shift_z;
        auto const lowered_x = up.x * glyph->height;
        auto const lowered_y = up.y * glyph->height;
        auto const lowered_z = up.z * glyph->height;
        engine::Vector3<float> const second = {.x = top_x - lowered_x, .y = top_y - lowered_y, .z = top_z - lowered_z};
        auto const advance_x = right.x * glyph->width;
        auto const advance_y = right.y * glyph->width;
        auto const advance_z = right.z * glyph->width;
        engine::Vector3<float> const third = {.x = second.x + advance_x, .y = second.y + advance_y, .z = second.z + advance_z};
        engine::Vector3<float> const fourth = {.x = top_x + advance_x, .y = top_y + advance_y, .z = top_z + advance_z};
        target->begin_primitives(engine::DynamicPrimitiveType::quads);
        emit_glyph_quad(target, glyph, {.x = top_x, .y = top_y, .z = top_z}, second, third, fourth);
        target->end_primitives();
    }
    engine::gui::end_gui_material_pass(pass);
    engine::end_dynamic_draw(target);
}

void EditorGridRenderer::draw_axis_label(engine::RendererContext* context, std::uint32_t color, char const* text,
                                         engine::Matrix4x4<float> const* inverse_projection, float depth, float x, float y) const {
    auto* const font = axis_font.get();
    if (font == nullptr) {
        return;
    }
    auto* const pass = static_cast<engine::gui::GuiMaterialPass*>(engine::gui::gui_material_pass());
    auto* const target = engine::gui::begin_gui_material_pass(pass, context, INVERTED_OVERLAY, font);
    pass->set_color(target, color);
    engine::Vector2<float> position = {.x = static_cast<float>(engine::round_to_integer(x)), .y = static_cast<float>(engine::round_to_integer(y))};
    if (engine::RendererStaticFlags::instance().frame_latency_control_available) {
        position = {.x = position.x + NEGATIVE_HALF, .y = position.y + HALF};
    }
    engine::Vector4<float> const clip = {.x = position.x, .y = position.y, .z = depth, .w = 1.0f};
    auto const projected = *inverse_projection * clip;
    engine::Vector3<float> pen = {.x = projected.x / projected.w, .y = projected.y / projected.w, .z = projected.z / projected.w};
    engine::Vector3<float> right;
    engine::rotate_vector_matrix4x4_dispatched(*inverse_projection, RIGHT_AXIS, right);
    engine::Vector3<float> up;
    engine::rotate_vector_matrix4x4_dispatched(*inverse_projection, UP_AXIS, up);
    target->begin_primitives(engine::DynamicPrimitiveType::quads);
    engine::Utf8Decoder decoder = {.cursor = text, .invalid = false};
    while (true) {
        auto const character = decoder.next();
        if (character == 0) {
            break;
        }
        auto* const glyph = font->find_glyph(character);
        if (glyph == nullptr) {
            continue;
        }
        auto const lower_left = glyph->advance_spatial_pen(&right, &up, &pen);
        auto const lowered_z = glyph->height * up.z;
        auto const lowered_x = glyph->height * up.x;
        auto const lowered_y = glyph->height * up.y;
        engine::Vector3<float> const second = {.x = lower_left.x - lowered_x, .y = lower_left.y - lowered_y, .z = lower_left.z - lowered_z};
        auto const advance_x = right.x * glyph->width;
        auto const advance_y = right.y * glyph->width;
        auto const advance_z = glyph->width * right.z;
        engine::Vector3<float> const third = {.x = second.x + advance_x, .y = second.y + advance_y, .z = second.z + advance_z};
        engine::Vector3<float> const fourth = {.x = lower_left.x + advance_x, .y = lower_left.y + advance_y, .z = lower_left.z + advance_z};
        emit_glyph_quad(target, glyph, lower_left, second, third, fourth);
    }
    target->end_primitives();
    engine::gui::end_gui_material_pass(pass);
    engine::end_dynamic_draw(target);
}

void EditorGridRenderer::draw_axes(engine::RendererContext* context, engine::ViewState const* view_state, engine::Vector3<float> const*,
                                   std::array<std::int32_t, 2> const* size, float plane_x, float plane_y, float plane_z, std::int32_t axis_code) {
    if ((*size)[0] < 1 || (*size)[1] < 1) {
        return;
    }
    draw_origin_marker(context, &view_state->view, plane_x, plane_y, plane_z);
    engine::Matrix4x4<float> expanded_view;
    engine::convert_to_matrix4x4<float, float>(view_state->view, expanded_view);
    auto matrix = view_state->projection;
    engine::multiply_matrix4x4_dispatched(matrix, expanded_view, matrix);
    engine::Matrix4x4<float> viewport;
    viewport.columns[0] = {.x = static_cast<float>((*size)[0]) * HALF, .y = 0.0f, .z = 0.0f, .w = 0.0f};
    viewport.columns[1] = {.x = 0.0f, .y = static_cast<float>((*size)[1]) * HALF, .z = 0.0f, .w = 0.0f};
    viewport.columns[2] = {.x = 0.0f, .y = 0.0f, .z = 1.0f, .w = 0.0f};
    viewport.columns[3] = {.x = static_cast<float>((*size)[0]) * HALF, .y = static_cast<float>((*size)[1]) * HALF, .z = 0.0f, .w = 1.0f};
    engine::multiply_matrix4x4_dispatched(viewport, matrix, matrix);
    engine::invert_matrix4x4_dispatched(matrix, matrix);
    auto const depth = engine::depth_range_zero_to_one() ? HALF : 0.0f;
    if (static_cast<std::uint32_t>(axis_code) > maximum_axis_code) {
        return;
    }
    auto const& labels = AXIS_LABELS[static_cast<std::size_t>(axis_code)];
    draw_left_label(context, labels.left, &matrix, depth, size);
    draw_right_label(context, labels.right, &matrix, depth, size);
    draw_bottom_label(context, labels.bottom, &matrix, depth, size);
    draw_top_label(context, labels.top, &matrix, depth, size);
}
}
