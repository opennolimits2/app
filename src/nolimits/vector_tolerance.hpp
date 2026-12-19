#pragma once

#include "engine/vector.hpp"

namespace nolimits {

bool vectors_nearly_equal(engine::Vector3<double> const* first, engine::Vector3<double> const* second, double tolerance);

}
