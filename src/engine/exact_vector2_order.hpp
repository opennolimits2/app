#pragma once

#include "engine/linear_algebra.hpp"
#include "engine/vector.hpp"

namespace engine {
struct ExactVector2Order {
    bool operator()(Vector2<float> const& left, Vector2<float> const& right) const;
};
}
