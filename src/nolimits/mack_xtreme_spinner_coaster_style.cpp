#include "nolimits/mack_xtreme_spinner_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/coupler_gear.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/mack_xtreme_spinner_spinning_car.hpp"
#include "nolimits/spinning_car.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/train.hpp"
#include "nolimits/train_assembly.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
void MackXtremeSpinnerCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index,
                                                          std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath MackXtremeSpinnerCoasterStyle::car_modules_file_name(std::int32_t car_index, std::int32_t car_count) const {
    auto const position_in_unit = car_index % 3;
    if (position_in_unit == 2) {
        return engine::FilePath("spincar_modules.xml");
    }
    if (position_in_unit == 1) {
        if (car_index == 1) {
            return engine::FilePath("frontcar_modules.xml");
        }
        if (car_index == car_count - 2) {
            return engine::FilePath("rearcar_modules.xml");
        }
        return engine::FilePath("middlecar_modules.xml");
    }
    if (car_index == 0) {
        return engine::FilePath("wippe1_modules.xml");
    }
    return engine::FilePath("wippe2_modules.xml");
}

engine::FilePath MackXtremeSpinnerCoasterStyle::gear_modules_file_name(std::int32_t car_index, std::int32_t) const {
    auto const position_in_unit = car_index % 3;
    if (position_in_unit < 2) {
        return engine::FilePath("bogie_modules.xml");
    }
    if (position_in_unit == 2) {
        return engine::FilePath("coupler_modules.xml");
    }
    return {};
}

bool MackXtremeSpinnerCoasterStyle::apply_default_colors(CoasterStyleSettings* settings) const {
    CoasterStyle::apply_default_colors(settings);
    settings->car_color = 0xff647982;
    settings->seat_color = 0xff2c3b54;
    settings->harness_color = 0xff94cfff;
    settings->gear_color = 0xff9cbeff;
    settings->chassis_color = 0xff564142;
    settings->accent_color = 0xff6e90af;
    settings->second_accent_color = 0xff6c839a;
    settings->nylon_color = 0xff3b5798;
    settings->floor_color = 0xff6b6b6b;
    return true;
}

engine::FilePath MackXtremeSpinnerCoasterStyle::style_file_name() const {
    return engine::FilePath("base:data/coasterstyles/mack_xtreme_spinner/coasterstyle.xml");
}

void MackXtremeSpinnerCoasterStyle::complete_loading() {
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

std::unique_ptr<NLTrain> MackXtremeSpinnerCoasterStyle::create_train(std::uint8_t car_count) {
    auto train = std::make_unique<NLTrain>(shared_from_this());
    auto const& steering = train_shape.a_steering;
    auto const track_width = track_style->core.track_width;
    auto const make_gear = [&](std::int32_t index) {
        return make_steering_gear(index, false, false, steering.half_wheel_offset_z, {.x = 0.0, .y = 0.4, .z = 0.0}, track_width,
                                  steering.yaw_offset_x, steering.pitch_offset_y, 0.0, 0.0);
    };
    std::shared_ptr<Gear> coupler;
    auto offset = 0.0;
    for (std::int32_t index = 0; index < car_count; ++index) {
        auto const car_index = index + 1;
        auto const front_gear = make_gear(car_index);
        train->add_gear(front_gear, offset);
        auto const rear_gear = make_gear(car_index);
        offset = offset + steering.gear_offset_z;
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
            auto& previous_coupler = static_cast<CouplerGear&>(*coupler);
            previous_coupler.coupled_cars[1] = rear_car;
            previous_coupler.coupling_offsets[1] = -2.79;
        }
        front_gear->lock_car_index = train->add_car(std::shared_ptr<SpinningCar>(new MackXtremeSpinnerSpinningCar(rear_car)));
        if (index < car_count - 1) {
            coupler = make_coupler_gear(index + 2, train_shape.third_trace_height);
            offset = offset + 0.625;
            train->add_gear(coupler, offset);
            static_cast<CouplerGear&>(*coupler).coupled_cars[0] = rear_car;
            offset = offset + 0.625;
        }
    }
    return train;
}
}
