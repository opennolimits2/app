#include "nolimits/schwarzkopf_classic_looping_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"

#include <cstdint>

namespace nolimits {
void SchwarzkopfClassicLoopingCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void SchwarzkopfClassicLoopingCoasterStyle::add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const {
    add_schwarzkopf_classic_looping_car_edit_objects(this, stack, car, car_index, car_count);
}

engine::FilePath SchwarzkopfClassicLoopingCoasterStyle::style_file_name() const {
    return engine::FilePath("schwarzkopf/coasterstyle_classic.xml");
}

void SchwarzkopfClassicLoopingCoasterStyle::complete_loading() {
    train_shape.wheel_objects[0].assign_text("ls_wheela");
    train_shape.wheel_objects[1].assign_text("ls_wheelb");
    train_shape.wheel_objects[2].assign_text("ls_wheelc");
    train_shape.wheel_objects[3].assign_text("ls_wheeld");
}

engine::FilePath SchwarzkopfClassicLoopingCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("schwarzkopfbogey_loopingstar");
}

engine::FilePath SchwarzkopfClassicLoopingCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 1) {
        return engine::FilePath("frontcar_classic");
    }
    if (car_index == 0) {
        return {};
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("middlecar_classic");
    }
    return engine::FilePath("rearcar_classic");
}
}
