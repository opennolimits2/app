#pragma once

#include "nolimits/car.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/train.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {

std::shared_ptr<Car> make_front_balanced_car(std::int32_t index);
std::shared_ptr<Car> make_back_balanced_car(std::int32_t index);
std::shared_ptr<Gear> make_single_wheel_gear(std::int32_t index, double pivot_height, double coupling_distance);
std::shared_ptr<Gear> make_coupler_gear(std::int32_t index, double pivot_height);
std::shared_ptr<Gear> make_double_wheel_railroad_gear(std::int32_t index, double half_bogie_spacing);
std::shared_ptr<Gear> make_steering_gear(std::int32_t index, bool has_steering_linkage, bool swings_before_steering, double half_bogie_spacing,
                                           engine::Vector3<double> const& coupler_offset, double track_width, double yaw_offset_x,
                                           double pitch_offset_y, double steering_bar_offset_x, double steering_bar_offset_z);
void link_carrier(Gear& gear, std::shared_ptr<Car> const& car, double offset);
void link_simple_carrier(Gear& gear, std::shared_ptr<Car> const& car, double offset);
void attach_gears(Car& car, std::shared_ptr<Gear> const& front_gear, std::shared_ptr<Gear> const& rear_gear);

}
