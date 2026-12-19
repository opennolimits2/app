#pragma once

#include "engine/matrix.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/front_balanced_car.hpp"

#include <cstdint>

namespace nolimits {
struct FrontBalancedCar;

struct PTCFrontBalancedCar : FrontBalancedCar {
    explicit PTCFrontBalancedCar(std::int32_t index);
    void update_after_frames() override;

private:
    static void place_trailing_bogie(engine::Matrix4x3rm<double>& bogie_frame, engine::Matrix4x3rm<double> const& car_frame, double distance,
                                     engine::Matrix4x3rm<double> const& previous_bogie_frame);
};
}
