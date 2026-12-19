#include "nolimits/edit_object_draw_points.hpp"

#include "engine/linear_algebra.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/edit_object_draw.hpp"

#include <cstdint>

namespace nolimits {

EditObjectDrawState const* draw_state_at(EditObjectDrawObject const* object, std::int32_t index) {
    return object->owner->draw_states.data() + index;
}

engine::Vector3<float> vertex_point(EditObjectDrawObject const* object, EditObjectDrawState const* state, engine::Vector3<float> const& point, float scale) {
    auto position = point;
    if (!object->frame_is_identity) {
        engine::Vector3<float> transformed;
        engine::transform_point_matrix4x3rm_dispatched(object->frame, point, transformed);
        position = transformed;
    }
    if (scale == 1.0f) {
        return position;
    }
    engine::Vector3<float> const origin = {.x = state->scale_origin[0], .y = state->scale_origin[1], .z = state->scale_origin[2]};
    return origin + (position - origin) * scale;
}

}
