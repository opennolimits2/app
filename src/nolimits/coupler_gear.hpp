#pragma once

#include "engine/matrix.hpp"
#include "nolimits/averager.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/gear.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {
struct Gear;
struct Car;

struct CouplerGear : Gear {
    CouplerGear(std::int32_t index, double new_pivot_height);
    void update_object_frames() override;
    void apply_pose() override;

    std::array<double, 2> coupling_offsets = {};
    std::array<std::weak_ptr<Car>, 2> coupled_cars;
    engine::Matrix4x3rm<float> render_frame;
};
}
