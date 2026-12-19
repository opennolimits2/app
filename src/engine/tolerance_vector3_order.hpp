#pragma once

#include "engine/linear_algebra.hpp"
#include "engine/vector.hpp"

namespace engine {
struct ToleranceVector3Order {
    bool operator()(Vector3<float> const& left, Vector3<float> const& right) const;
};
}
