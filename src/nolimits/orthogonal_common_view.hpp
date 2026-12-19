#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "nolimits/common_view.hpp"

#include <cstdint>

namespace engine {
struct RendererContext;
}

namespace nolimits {
struct EditorGridRenderer;

struct OrthogonalCommonView : CommonView {
    static constexpr float DEFAULT_ZOOM = 10.0f;

    float zoom = DEFAULT_ZOOM;
    engine::Vector3<float> center;
    float target_zoom = DEFAULT_ZOOM;
    engine::Vector2<float> target_center;
    engine::Vector2<float> anchor_world;
    engine::Vector2<float> anchor_offset;
    bool anchored = false;
    bool navigating = false;

    OrthogonalCommonView(std::uint16_t mode, engine::Vector3<float> center_position);

    engine::Vector3<float> camera_position() const override;
    void place_camera(engine::Vector3<float> const* position, engine::Vector3<float> const* direction, engine::Vector3<float> const* up) override;
    void layout(engine::gui::Size const& available, engine::gui::Size& size, engine::gui::Point& scroll) override;
    void plane_corners(engine::Vector3<float> const& position, float half_width, float half_height, float rotation,
                       engine::Vector3<float>* corners) const override;
    float current_zoom() const override;
    bool set_zoom(float value) override;
    virtual engine::Vector2<float> world_half_extent() const;
    virtual engine::Vector2<float> plane_point(engine::Vector3<float> const& point) const = 0;
    virtual void set_plane_center(engine::Vector2<float> const& point) = 0;

    bool zoom_by(float factor, engine::Vector2<float> const* pointer_offset);
    void pan_by(engine::Vector2<float> const& pixels, bool smoothed);
    void reset(engine::Vector3<float> const& position);
    bool advance_navigation(float seconds);
    void stop_navigation();

protected:
    struct GridPlane {
        engine::Vector3<float> (*place)(float constant, float horizontal, float vertical);
        float constant;
        engine::Vector3<float> axis_point;
        std::int32_t axis_code;
    };

    void update_orthogonal(engine::gui::Rect const& viewport, float rotation_x, float rotation_y, float far_distance);
    void draw_orthogonal_grid(engine::RendererContext* context, EditorGridRenderer* grid, engine::ViewState const* grid_view_state, std::int32_t width,
                              std::int32_t height, float unit_scale, float horizontal_center, float vertical_center, GridPlane const& plane) const;

private:
    static float clamped_zoom(float value);
    engine::Vector2<float> clamped_center(engine::Vector2<float> const& point) const;
    void begin_navigation();
    void apply_navigation(float next_zoom, engine::Vector2<float> const& next_center);
};
}
