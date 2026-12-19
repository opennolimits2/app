#pragma once

#include "engine/vector.hpp"
#include "nolimits/edit_object_draw_object.hpp"
#include "nolimits/edit_object_draw_state.hpp"

#include <cstdint>

namespace nolimits {

EditObjectDrawState const* draw_state_at(EditObjectDrawObject const* object, std::int32_t index);
engine::Vector3<float> vertex_point(EditObjectDrawObject const* object, EditObjectDrawState const* state, engine::Vector3<float> const& point, float scale);

}
