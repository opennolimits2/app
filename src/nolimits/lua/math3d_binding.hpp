#pragma once

#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

#include <sol/sol.hpp>

namespace nolimits::lua {

using Vector3f = engine::Vector3<float>;
using Vector4f = engine::Vector4<float>;
using Matrix4x4f = engine::Matrix4x4<float>;

void bind_math3d(sol::state& state, sol::table types);

}
