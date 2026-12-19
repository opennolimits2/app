#include "nolimits/sky_billboard.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/scalar_math.hpp"

#include <array>

namespace nolimits {

BillboardAxes billboard_axes(engine::Vector3<float> const& direction, engine::Vector3<float> const& up, engine::Vector3<float> const& camera_left,
                             engine::Vector3<float> const& forward) {
    engine::Vector3<float> cross_up;
    engine::cross_generic(direction, up, cross_up);
    auto const cross_length = engine::length(cross_up);
    auto const is_small = cross_length < 0x1p-22f;
    auto const unit_cross = is_small ? engine::Vector3<float>{} : cross_up * (1.0f / cross_length);
    auto const blend = engine::propagating_minimum(is_small ? 0.0f : cross_length * 10.0f, 1.0f);
    auto const mixed = unit_cross * blend + camera_left * (1.0f - blend);
    BillboardAxes axes;
    axes.first = engine::normalized(engine::normalized(mixed));
    engine::cross_generic(axes.first, forward, axes.second);
    return axes;
}

std::array<engine::Vector3<float>, 4> billboard_corners(engine::Vector3<float> const& center, engine::Vector3<float> const& first,
                                                      engine::Vector3<float> const& second) {
    auto const plus = center + first;
    auto const minus = center - first;
    return {{
        second + plus,
        second + minus,
        plus - second,
        minus - second,
    }};
}

}
