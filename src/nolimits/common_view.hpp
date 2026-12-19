#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

struct RendererContext;

}

namespace nolimits {

struct PlayViewController;
struct EditorGridRenderer;

struct CommonView {
    engine::ViewState view_state;
    bool orthogonal = false;
    bool orthogonal_flag = false;
    bool panning_allowed = false;
    bool terrain_toggle_allowed = false;
    bool terrain_always_drawn = false;

    virtual ~CommonView();
    virtual engine::Vector3<float> camera_position() const = 0;
    virtual void update(engine::gui::Rect const& viewport) = 0;
    virtual char const* name() const = 0;
    virtual void layout(engine::gui::Size const& available, engine::gui::Size& size, engine::gui::Point& scroll) = 0;
    virtual void draw_grid(engine::RendererContext* context, EditorGridRenderer* grid, engine::ViewState const* grid_view_state, std::int32_t width,
                           std::int32_t height, float unit_scale);
    virtual void plane_corners(engine::Vector3<float> const& position, float half_width, float half_height, float rotation,
                               engine::Vector3<float>* corners) const = 0;
    virtual void place_camera(engine::Vector3<float> const* position, engine::Vector3<float> const* direction, engine::Vector3<float> const* up);
    virtual bool move(float time_step, bool enabled);
    virtual void set_field_of_view(float value);
    virtual float current_zoom() const;
    virtual bool set_zoom(float value);

    bool is_orthogonal() const;
    void view_plane(engine::Plane<float>* plane) const;
    bool project_to_near_plane(engine::Vector3<float>& point) const;
    engine::Vector3<double> projected_position(engine::Vector3<double> const& position) const;
};

}
