#include "engine/vector2_curve_key.hpp"

namespace engine {
Vector2<float> Vector2CurveKey::offset_value(float offset) const {
    return {.x = value.x + offset, .y = value.y + offset};
}
}
