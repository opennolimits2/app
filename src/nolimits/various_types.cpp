#include "nolimits/various_types.hpp"

#include "engine/intersection.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/interaction_object.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

namespace nolimits {
namespace {
constexpr float ORTHOGONALITY_TOLERANCE = 0.001f;
constexpr engine::Vector3<float> MINIMUM_CAMERA_POSITION = {.x = -766.5f, .y = -48.5f, .z = -766.5f};
constexpr engine::Vector3<float> MAXIMUM_CAMERA_POSITION = {.x = 766.5f, .y = 498.5f, .z = 766.5f};

engine::Vector3<float> normalized_axis(engine::Vector4<float> const& column) {
    auto const length = std::sqrt(column.x * column.x + column.y * column.y + column.z * column.z);
    if (length < engine::small_magnitude_bound) {
        return {};
    }
    auto const inverse = 1.0f / length;
    return {.x = column.x * inverse, .y = column.y * inverse, .z = column.z * inverse};
}

bool is_zero_axis(engine::Vector3<float> const& axis) {
    return axis.x == 0.0f && axis.y == 0.0f && axis.z == 0.0f;
}

float dot_product(engine::Vector3<float> const& first, engine::Vector3<float> const& second) {
    return first.x * second.x + first.y * second.y + first.z * second.z;
}

bool is_orthonormal_basis(engine::Vector3<float> const& x_axis, engine::Vector3<float> const& y_axis, engine::Vector3<float> const& z_axis) {
    if (is_zero_axis(x_axis) || is_zero_axis(y_axis) || is_zero_axis(z_axis)) {
        return false;
    }
    return std::fabs(dot_product(x_axis, y_axis)) <= ORTHOGONALITY_TOLERANCE && std::fabs(dot_product(x_axis, z_axis)) <= ORTHOGONALITY_TOLERANCE &&
           std::fabs(dot_product(y_axis, z_axis)) <= ORTHOGONALITY_TOLERANCE;
}

void store_axis(engine::Vector4<float>& column, engine::Vector3<float> const& axis) {
    column.x = axis.x;
    column.y = axis.y;
    column.z = axis.z;
}
}

void sanitize_external_camera_matrix(engine::Matrix4x4<float>& matrix) {
    auto& columns = matrix.columns;
    columns[0].w = 0.0f;
    columns[1].w = 0.0f;
    columns[2].w = 0.0f;
    columns[3].w = 1.0f;
    columns[3].x = engine::clamped(columns[3].x, MINIMUM_CAMERA_POSITION.x, MAXIMUM_CAMERA_POSITION.x);
    columns[3].y = engine::clamped(columns[3].y, MINIMUM_CAMERA_POSITION.y, MAXIMUM_CAMERA_POSITION.y);
    columns[3].z = engine::clamped(columns[3].z, MINIMUM_CAMERA_POSITION.z, MAXIMUM_CAMERA_POSITION.z);
    auto x_axis = normalized_axis(columns[0]);
    auto y_axis = normalized_axis(columns[1]);
    auto z_axis = normalized_axis(columns[2]);
    if (!is_orthonormal_basis(x_axis, y_axis, z_axis)) {
        x_axis = {.x = 1.0f};
        y_axis = {.y = 1.0f};
        z_axis = {.z = 1.0f};
    }
    store_axis(columns[0], x_axis);
    store_axis(columns[1], y_axis);
    store_axis(columns[2], z_axis);
}

void const* registerable_entity_object_interface_identifier() {
    static std::byte identifier{};
    return &identifier;
}

void const* interaction_object_interface_identifier() {
    static std::byte identifier{};
    return &identifier;
}

void const* external_ride_camera_interface_identifier() {
    static std::byte identifier{};
    return &identifier;
}

engine::IntrusivePointer<NLInteractionObject> create_interaction_object(InteractionObjectType type) {
    auto* const object = new NLInteractionObject(type);
    engine::IntrusivePointer<NLInteractionObject> result{object};
    register_interaction_object(object);
    return result;
}

}
