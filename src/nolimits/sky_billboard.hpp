#pragma once

#include "engine/vector.hpp"

#include <array>

namespace nolimits {

struct BillboardAxes {
    engine::Vector3<float> first;
    engine::Vector3<float> second;
};

BillboardAxes billboard_axes(engine::Vector3<float> const& direction, engine::Vector3<float> const& up, engine::Vector3<float> const& camera_left,
                             engine::Vector3<float> const& forward);

std::array<engine::Vector3<float>, 4> billboard_corners(engine::Vector3<float> const& center, engine::Vector3<float> const& first,
                                                      engine::Vector3<float> const& second);

}
