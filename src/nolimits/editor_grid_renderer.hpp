#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/color.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"
#include "nolimits/common_view.hpp"
#include "nolimits/edit_view.hpp"
#include "nolimits/terrain.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace engine::gui {
struct TextureGlyphFont;
}

namespace nolimits {
struct EditorGridRenderer {
    std::shared_ptr<engine::Shader> shader;
    engine::DynamicDraw* draw = nullptr;
    std::shared_ptr<engine::gui::TextureGlyphFont> axis_font;
    double spacing_scale = 0;
    double unit_scale = 0;
    float zoom = 0;
    std::array<float, 2> half_texel_offset;
    std::array<std::uint32_t, 3> level_colors;
    std::uint32_t shadow_color = 0;
    std::uint32_t text_color = 0;

    struct Level {
        double spacing = 0;
        engine::PackedColor color;
        bool visible = false;
    };

    EditorGridRenderer();
    EditorGridRenderer(EditorGridRenderer const&) = delete;
    EditorGridRenderer& operator=(EditorGridRenderer const&) = delete;
    void configure(float new_zoom, double new_unit_scale);
    void begin(engine::RendererContext* context);
    void add_line(std::uint32_t color, float from_x, float from_y, float from_z, float to_x, float to_y, float to_z);
    void end();
    Level level_spacing(std::int32_t level) const;
    void draw_axes(engine::RendererContext* context, engine::ViewState const* view_state, engine::Vector3<float> const* center,
                   std::array<std::int32_t, 2> const* size, float plane_x, float plane_y, float plane_z, std::int32_t axis_code);
    void draw_origin_marker(engine::RendererContext* context, engine::Matrix4x3rm<float> const* view, float x, float y, float z) const;
    void draw_axis_label(engine::RendererContext* context, std::uint32_t color, char const* text, engine::Matrix4x4<float> const* inverse_projection,
                         float depth, float x, float y) const;
    void draw_bottom_label(engine::RendererContext* context, char const* text, engine::Matrix4x4<float> const* inverse_projection, float depth,
                           std::array<std::int32_t, 2> const* size) const;
    void draw_top_label(engine::RendererContext* context, char const* text, engine::Matrix4x4<float> const* inverse_projection, float depth,
                        std::array<std::int32_t, 2> const* size) const;
    void draw_left_label(engine::RendererContext* context, char const* text, engine::Matrix4x4<float> const* inverse_projection, float depth,
                         std::array<std::int32_t, 2> const* size) const;
    void draw_right_label(engine::RendererContext* context, char const* text, engine::Matrix4x4<float> const* inverse_projection, float depth,
                          std::array<std::int32_t, 2> const* size) const;
};
}
