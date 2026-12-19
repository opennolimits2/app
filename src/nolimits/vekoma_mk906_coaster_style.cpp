#include "nolimits/vekoma_mk906_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style_car_modules.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/coupler_gear.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/track_slot_modules.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/train_assembly.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>

namespace nolimits {
SlotModuleLists VekomaMK906CoasterStyle::load_car_modules(engine::JobState*, OptionNames const*, std::int32_t car_index,
                                                            std::int32_t car_count) const {
    SlotModuleLists lists;
    if ((car_index & 1) != 0) {
        lists.emplace_module(engine::FilePath("rear"));
    } else {
        lists.emplace_module(engine::FilePath("front"));
    }
    if (car_index == 0) {
        lists.emplace_module(engine::FilePath("frontbumper.lwo"));
        return lists;
    }
    lists.emplace_module(engine::FilePath("frontcoupler.lwo"));
    if (car_count - 1 == car_index) {
        lists.emplace_module(engine::FilePath("rearbumper.lwo"));
        return lists;
    }
    lists.emplace_module(engine::FilePath("rearcoupler.lwo"));
    return lists;
}

std::unique_ptr<NLTrain> VekomaMK906CoasterStyle::create_train(std::uint8_t car_count) {
    auto train = std::make_unique<NLTrain>(shared_from_this());
    auto const& steering = train_shape.a_steering;
    auto const track_width = track_style->core.track_width;
    std::shared_ptr<Gear> coupler;
    auto offset = 0.0;
    for (std::int32_t index = 0; index < car_count; ++index) {
        auto const car_index = index + 1;
        auto const make_gear = [&] {
            return make_steering_gear(car_index, false, false, steering.half_wheel_offset_z, steering.coupler_offset, track_width, steering.yaw_offset_x, steering.pitch_offset_y, 0.0, 0.0);
        };
        auto const front_gear = make_gear();
        train->add_gear(front_gear, offset);
        auto const rear_gear = make_gear();
        offset = steering.gear_offset_z + offset;
        train->add_gear(rear_gear, offset);
        auto const front_car = make_front_balanced_car(car_index);
        attach_gears(*front_car, front_gear, rear_gear);
        train->add_car(front_car);
        auto const rear_car = make_back_balanced_car(car_index);
        attach_gears(*rear_car, front_gear, rear_gear);
        train->add_car(rear_car);
        link_carrier(*front_gear, front_car, 0.0);
        link_carrier(*rear_gear, rear_car, 0.0);
        if (coupler != nullptr) {
            auto& previous_coupler = *static_cast<CouplerGear*>(coupler.get());
            previous_coupler.coupled_cars[0] = front_car;
            previous_coupler.coupling_offsets[0] = -0.76;
        }
        if (index < car_count - 1) {
            coupler = make_coupler_gear(index + 2, train_shape.third_trace_height);
            offset = offset + 0x1.bd70a3d70a3d8p-1;
            train->add_gear(coupler, offset);
            auto& next_coupler = *static_cast<CouplerGear*>(coupler.get());
            next_coupler.coupled_cars[1] = rear_car;
            offset = offset + 1.07;
            next_coupler.coupling_offsets[1] = 0.55;
        }
    }
    return train;
}

void VekomaMK906CoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath VekomaMK906CoasterStyle::style_file_name() const {
    return engine::FilePath("vek_mk906_style.xml");
}

void VekomaMK906CoasterStyle::complete_loading() {
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

engine::FilePath VekomaMK906CoasterStyle::gear_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index % 3 == 2) {
        return engine::FilePath("coupler");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("bogie1");
    }
    return engine::FilePath("bogie2");
}
}
