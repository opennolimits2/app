#include "nolimits/intamin_rocket_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"

#include <cstdint>

namespace nolimits {
void IntaminRocketCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void IntaminRocketCoasterStyle::add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const {
    add_intamin_hyper_car_edit_objects(this, stack, car, car_index, car_count);
}

engine::FilePath IntaminRocketCoasterStyle::style_file_name() const {
    return engine::FilePath("int_rocket/coasterstyle.xml");
}

void IntaminRocketCoasterStyle::complete_loading() {
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

engine::FilePath IntaminRocketCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 1) {
        return engine::FilePath("introcketfrontcar");
    }
    if (car_index == 0) {
        return engine::FilePath("introcketzerocar");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("introcketmiddlecar");
    }
    return engine::FilePath("introcketrearcar");
}

engine::FilePath IntaminRocketCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("introcketbogey");
}
}
