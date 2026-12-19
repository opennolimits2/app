#include "nolimits/gerstlauer_spinning_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/coupler_gear.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/gerstlauer_spinning_car.hpp"
#include "nolimits/spinning_car.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/train_assembly.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>

namespace nolimits {
std::unique_ptr<NLTrain> GerstlauerSpinningCoasterStyle::create_train(std::uint8_t car_count) {
    auto train = std::make_unique<NLTrain>(shared_from_this());
    std::shared_ptr<Gear> coupler;
    auto const count = std::max<std::int32_t>(car_count, 1);
    auto offset = 0.0;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const car_index = index + 1;
        auto const front_gear = make_simple_steering_gear(car_index);
        train->add_gear(front_gear, offset);
        auto const rear_gear = make_simple_steering_gear(car_index);
        offset = train_shape.simple_steering.gear_offset_z + offset;
        train->add_gear(rear_gear, offset);
        auto const chassis = make_back_balanced_car(car_index);
        attach_gears(*chassis, front_gear, rear_gear);
        train->add_car(chassis);
        if (coupler != nullptr) {
            auto& previous_coupler = *static_cast<CouplerGear*>(coupler.get());
            previous_coupler.coupled_cars[0] = chassis;
            previous_coupler.coupling_offsets[0] = -1.7;
        }
        front_gear->lock_car_index = train->add_car(std::shared_ptr<SpinningCar>(new GerstlauerSpinningCar(chassis)));
        if (index < count - 1) {
            coupler = make_coupler_gear(index + 2, train_shape.third_trace_height);
            offset = offset + 1.0;
            train->add_gear(coupler, offset);
            auto& next_coupler = *static_cast<CouplerGear*>(coupler.get());
            next_coupler.coupled_cars[1] = chassis;
            offset = offset + 1.0;
            next_coupler.coupling_offsets[1] = 0.6;
        }
    }
    return train;
}

void GerstlauerSpinningCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects_except_third_gears(stack, gear, gear_index, gear_count);
}

engine::FilePath GerstlauerSpinningCoasterStyle::style_file_name() const {
    return engine::FilePath("gerst_spinner/coasterstyle.xml");
}

void GerstlauerSpinningCoasterStyle::complete_loading() {
    train_shape.alternative_eye_offset = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    train_shape.alternative_eye_offset_used = true;
}

engine::FilePath GerstlauerSpinningCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t) const {
    return engine::FilePath((car_index & 1) == 0 ? "spinnergear" : "spinnerbody");
}

engine::FilePath GerstlauerSpinningCoasterStyle::gear_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index % 3 == 1) {
        return engine::FilePath("spinnerbogie_back");
    }
    if (car_index % 3 != 0) {
        return engine::FilePath("coupler");
    }
    return engine::FilePath("spinnerbogie_front");
}
}
