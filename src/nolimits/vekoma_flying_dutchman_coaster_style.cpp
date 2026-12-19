#include "nolimits/vekoma_flying_dutchman_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <algorithm>
#include <cstdint>

namespace nolimits {
void VekomaFlyingDutchmanCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void VekomaFlyingDutchmanCoasterStyle::complete_loading() {
    auto& shape = train_shape;
    shape.flyer_type = FlyerType::vekoma_flyer;
    auto& flyer_car = shape.flyer_car_parameters;
    flyer_car.origin[0] = 0.34;
    std::fill_n(flyer_car.presence_flags.begin(), 4, 1);
    flyer_car.tilt_angle_degrees = 60.0;
    flyer_car.pivot_offsets[0] = {-0.237, 0.46, -1.202};
    flyer_car.pivot_offsets[1] = {-0.275, 0.132, -0.483};
    flyer_car.pivot_offsets[2] = {0.0, 0.404, -0.875};
    flyer_car.pivot_offsets[3] = {0.0, 0.152, -0.361};
    flyer_car.pivot_offsets[4] = {0.237, 0.46, -1.202};
    flyer_car.pivot_offsets[5] = {0.275, 0.132, -0.483};
    flyer_car.pivot_offsets[6] = {0.0, 0.0, 0.155};
    has_flyer_car_ride_control = true;
    shape.lowered_seats_object = engine::FilePath("base:data/coasterstyles/vek_flyer/FlyingDutchman_station_lowerseats");
    shape.raised_seats_object = engine::FilePath("base:data/coasterstyles/vek_flyer/FlyingDutchman_station_raiseseats");
}

engine::FilePath VekomaFlyingDutchmanCoasterStyle::style_file_name() const {
    return engine::FilePath("vek_flyer/coasterstyle.xml");
}

engine::FilePath VekomaFlyingDutchmanCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 0) {
        return engine::FilePath("vekflyerfrontcar");
    }
    return engine::FilePath("vekflyercar");
}

engine::FilePath VekomaFlyingDutchmanCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("vekflyerbogie");
}
}
