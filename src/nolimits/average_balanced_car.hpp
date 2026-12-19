#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/averager.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/double_suspended_car.hpp"
#include "nolimits/gear.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct Gear;

struct AverageBalancedCar : DoubleSuspendedCar {
    explicit AverageBalancedCar(std::int32_t index);
    void update_frame() override;
    void apply_pose() override;
    void update_object_frames() override;
    Gear* balancing_gear() const override;

    engine::Matrix4x3rm<float> render_frame;
    std::array<engine::Matrix4x3rm<float>, 2> side_frames;

private:
    static float elevation(engine::Vector3<double> const& direction);
    static void tilt_around_axle(engine::Matrix4x3rm<float>& tilted_frame, float angle);
};
}
