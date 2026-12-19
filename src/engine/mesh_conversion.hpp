#pragma once

#include "engine/exact_vector2_order.hpp"
#include "engine/exact_vector3_order.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/tolerance_vector3_order.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <vector>

namespace engine {
struct Model;

template <typename Value, typename Order, std::int32_t assert_line>
struct ValueIndices {
    using ValueType = Value;

    std::map<Value, std::size_t, Order> lookup;
    std::vector<Value> values;
    std::size_t maximum_count;

    explicit ValueIndices(std::size_t maximum_count);

    static void clear(ValueIndices* indices);
    void reserve(std::size_t count);
    std::size_t index_or_add(Value const& value);
};

using Vector3Indices = ValueIndices<Vector3<float>, ExactVector3Order, 0x10f>;
using Vector2Indices = ValueIndices<Vector2<float>, ExactVector2Order, 0x13d>;
using NormalIndices = ValueIndices<Vector3<float>, ToleranceVector3Order, 0x182>;
using IdentifierIndices = ValueIndices<std::uint32_t, std::less<std::uint32_t>, 0x1ab>;

float spot_exponent(float cone_half_angle, float hotspot_half_angle);
}
