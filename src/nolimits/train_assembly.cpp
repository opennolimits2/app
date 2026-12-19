#include "nolimits/train_assembly.hpp"

#include "nolimits/a_steering_gear.hpp"
#include "nolimits/back_balanced_car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coupler_gear.hpp"
#include "nolimits/double_suspended_car.hpp"
#include "nolimits/double_wheel_railroad_gear.hpp"
#include "nolimits/front_balanced_car.hpp"
#include "nolimits/simple_steering_gear.hpp"
#include "nolimits/single_wheel_gear.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {

std::shared_ptr<Car> make_front_balanced_car(std::int32_t index) {
    return std::make_shared<FrontBalancedCar>(index);
}

std::shared_ptr<Car> make_back_balanced_car(std::int32_t index) {
    return std::make_shared<BackBalancedCar>(index);
}

std::shared_ptr<Gear> make_single_wheel_gear(std::int32_t index, double pivot_height, double coupling_distance) {
    return std::make_shared<SingleWheelGear>(index, pivot_height, coupling_distance);
}

std::shared_ptr<Gear> make_coupler_gear(std::int32_t index, double pivot_height) {
    return std::make_shared<CouplerGear>(index, pivot_height);
}

std::shared_ptr<Gear> make_double_wheel_railroad_gear(std::int32_t index, double half_bogie_spacing) {
    return std::make_shared<DoubleWheelRailroadGear>(index, half_bogie_spacing);
}

std::shared_ptr<Gear> make_steering_gear(std::int32_t index, bool has_steering_linkage, bool swings_before_steering, double half_bogie_spacing,
                                           engine::Vector3<double> const& coupler_offset, double track_width, double yaw_offset_x,
                                           double pitch_offset_y, double steering_bar_offset_x, double steering_bar_offset_z) {
    return std::make_shared<ASteeringGear>(index, has_steering_linkage, swings_before_steering, half_bogie_spacing, coupler_offset, track_width,
                                             yaw_offset_x, pitch_offset_y, steering_bar_offset_x, steering_bar_offset_z);
}

void link_carrier(Gear& gear, std::shared_ptr<Car> const& car, double offset) {
    static_cast<ASteeringGear&>(gear).set_carrier_car(car, offset);
}

void attach_gears(Car& car, std::shared_ptr<Gear> const& front_gear, std::shared_ptr<Gear> const& rear_gear) {
    auto& suspended_car = static_cast<DoubleSuspendedCar&>(car);
    suspended_car.front_gear = front_gear;
    suspended_car.rear_gear = rear_gear;
}

void link_simple_carrier(Gear& gear, std::shared_ptr<Car> const& car, double offset) {
    static_cast<SimpleSteeringGear&>(gear).set_carrier_car(car, offset);
}

}
