#include "engine/tolerance_vector3_order.hpp"

#include "engine/linear_algebra.hpp"

namespace engine {
namespace {
constexpr float TOLERANCE = 0.00001f;

bool tolerance_less(float left, float right, bool& decided) {
    if (right - TOLERANCE > left) {
        decided = true;
        return true;
    }
    if (left - TOLERANCE > right) {
        decided = true;
        return false;
    }
    decided = false;
    return false;
}
}

bool ToleranceVector3Order::operator()(Vector3<float> const& left, Vector3<float> const& right) const {
    auto decided = false;
    auto const x_less = tolerance_less(left.x, right.x, decided);
    if (decided) {
        return x_less;
    }
    auto const y_less = tolerance_less(left.y, right.y, decided);
    if (decided) {
        return y_less;
    }
    return right.z - TOLERANCE > left.z;
}
}
