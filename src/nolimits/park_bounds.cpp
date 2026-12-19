#include "nolimits/park_bounds.hpp"

#include <cmath>
#include <cstddef>

namespace nolimits {
namespace {
constexpr float VIEW_HALF_EXTENT = 758;
constexpr float CAMERA_HALF_EXTENT = 766.5;

template <typename Component>
Component clamped(Component value, Component lower, Component upper) {
    return value > lower ? std::fmin(value, upper) : lower;
}

template <typename Component>
engine::Vector3<Component> clamped_to_park_bounds(engine::Vector3<Component> const& position) {
    auto half_extent = static_cast<Component>(768.0);
    return {
        .x = clamped(position.x, -half_extent, half_extent),
        .y = clamped(position.y, static_cast<Component>(-50.0), static_cast<Component>(500.0)),
        .z = clamped(position.z, -half_extent, half_extent),
    };
}
}

template <typename Component>
void clamp_to_park_bounds(engine::Vector3<Component>& position) {
    position = clamped_to_park_bounds(position);
}

void clamp_to_view_bounds(engine::Vector3<float>& position) {
    position = {
        .x = clamped(position.x, -VIEW_HALF_EXTENT, VIEW_HALF_EXTENT),
        .y = clamped(position.y, -VIEW_HALF_EXTENT, VIEW_HALF_EXTENT),
        .z = clamped(position.z, -VIEW_HALF_EXTENT, VIEW_HALF_EXTENT),
    };
}

void clamp_to_camera_bounds(engine::Vector3<float>& position) {
    position = {
        .x = clamped(position.x, -CAMERA_HALF_EXTENT, CAMERA_HALF_EXTENT),
        .y = clamped(position.y, -48.5f, 498.5f),
        .z = clamped(position.z, -CAMERA_HALF_EXTENT, CAMERA_HALF_EXTENT),
    };
}

template void clamp_to_park_bounds<float>(engine::Vector3<float>& position);
template void clamp_to_park_bounds<double>(engine::Vector3<double>& position);
}
