#include "nolimits/edit_object_draw_state.hpp"

#include "nolimits/edit_object.hpp"
#include "nolimits/edit_object_draw_points.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
bool EditObjectDrawState::matches(EditObjectDrawState const& other) const {
    if (color != other.color) {
        return false;
    }
    if (pixel_size != other.pixel_size) {
        return false;
    }
    if (scale_origin[0] != other.scale_origin[0]) {
        return false;
    }
    if (scale_origin[1] != other.scale_origin[1]) {
        return false;
    }
    if (scale_origin[2] != other.scale_origin[2]) {
        return false;
    }
    if (view_mode != other.view_mode) {
        return false;
    }
    if (light_direction[0] != other.light_direction[0]) {
        return false;
    }
    if (light_direction[1] != other.light_direction[1]) {
        return false;
    }
    if (light_direction[2] != other.light_direction[2]) {
        return false;
    }
    if (light_colors[0] != other.light_colors[0]) {
        return false;
    }
    if (light_colors[1] != other.light_colors[1]) {
        return false;
    }
    return light_colors[2] == other.light_colors[2];
}

float EditObjectDrawState::scale_for(EditObjectDrawView* view) const {
    auto const suppressed = view_mode && view_mode != view->orthographic;
    if (pixel_size != 0 && !suppressed) {
        return view->edit_object_pixel_world_length(&scale_origin, static_cast<std::int32_t>(pixel_size));
    }
    return 1.0f;
}
}
