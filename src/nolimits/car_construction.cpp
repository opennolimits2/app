#include "nolimits/a_steering_gear.hpp"

#include "nolimits/average_balanced_car.hpp"
#include "nolimits/car.hpp"
#include "nolimits/simple_steering_gear.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {

namespace {
void assign_carrier_car(std::weak_ptr<Car>& carrier, double& offset_field, bool& follows_bank_field, std::weak_ptr<Car> const& car,
                        double new_offset) {
    carrier = car;
    offset_field = new_offset;
    follows_bank_field = dynamic_cast<AverageBalancedCar*>(car.lock().get()) != nullptr;
}
}

void ASteeringGear::set_carrier_car(std::weak_ptr<Car> const& car, double new_axle_offset) {
    assign_carrier_car(carrier_car, axle_offset, follows_bank, car, new_axle_offset);
}

void SimpleSteeringGear::set_carrier_car(std::weak_ptr<Car> const& car, double new_axle_offset) {
    assign_carrier_car(carrier_car, axle_offset, follows_bank, car, new_axle_offset);
}
}
