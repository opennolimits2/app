#include "nolimits/gravity_group_timberliner_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/train_assembly.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>

namespace nolimits {
std::unique_ptr<NLTrain> GravityGroupTimberlinerCoasterStyle::create_train(std::uint8_t car_count) {
    auto train = std::make_unique<NLTrain>(shared_from_this());
    auto const& steering = train_shape.a_steering;
    auto const count = std::max<std::int32_t>(car_count, 1);
    auto const first_car = make_front_balanced_car(0);
    auto const zero_gear_bar_z = steering.mirrored_zero_gear_steering_bar == 0 ? steering.steering_bar_offset_z : -steering.steering_bar_offset_z;
    auto previous_gear = make_a_steering_gear(0, steering.half_wheel_offset_z, zero_gear_bar_z);
    train->add_gear(previous_gear, 0.0);
    link_carrier(*previous_gear, first_car, 0.0);
    auto rear_gear = make_a_steering_gear(1, steering.half_wheel_offset_z, steering.steering_bar_offset_z);
    auto offset = steering.zero_gear_offset_z + 0.0;
    train->add_gear(rear_gear, offset);
    attach_gears(*first_car, previous_gear, rear_gear);
    train->add_car(first_car);
    for (std::int32_t counter = 1; counter <= count; ++counter) {
        if (rear_gear == nullptr) {
            rear_gear = make_a_steering_gear(counter, steering.half_wheel_offset_z, steering.steering_bar_offset_z);
            offset = steering.gear_offset_z + offset;
            train->add_gear(rear_gear, offset);
        }
        auto const car = make_back_balanced_car(counter);
        attach_gears(*car, previous_gear, rear_gear);
        train->add_car(car);
        link_carrier(*rear_gear, car, 0.0);
        previous_gear = rear_gear;
        rear_gear.reset();
    }
    return train;
}

void GravityGroupTimberlinerCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void GravityGroupTimberlinerCoasterStyle::complete_loading() {
    train_shape.apply_wooden_friction_parameters();
    train_shape.rolling_sound_type = RollingSoundType::wooden;
}

engine::FilePath GravityGroupTimberlinerCoasterStyle::style_file_name() const {
    return engine::FilePath("tgg_timberliner/coasterstyle.xml");
}

engine::FilePath GravityGroupTimberlinerCoasterStyle::gear_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 0) {
        return engine::FilePath("timberlinerbogeyfront");
    }
    return engine::FilePath("timberlinerbogey");
}

engine::FilePath GravityGroupTimberlinerCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 1) {
        return engine::FilePath("timberlinerfront");
    }
    if (car_index == 0) {
        return engine::FilePath("timberlinerlead");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("timberlinermiddle");
    }
    return engine::FilePath("timberlinerrear");
}
}
