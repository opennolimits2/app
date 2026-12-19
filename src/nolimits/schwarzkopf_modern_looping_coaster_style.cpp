#include "nolimits/schwarzkopf_modern_looping_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"

#include <cstdint>

namespace nolimits {
void SchwarzkopfModernLoopingCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void SchwarzkopfModernLoopingCoasterStyle::add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const {
    add_schwarzkopf_classic_looping_car_edit_objects(this, stack, car, car_index, car_count);
}

engine::FilePath SchwarzkopfModernLoopingCoasterStyle::style_file_name() const {
    return engine::FilePath("schwarzkopf/coasterstyle_modern.xml");
}

void SchwarzkopfModernLoopingCoasterStyle::complete_loading() {
    train_shape.wheel_objects[0].assign_text("ol_wheela");
    train_shape.wheel_objects[1].assign_text("ol_wheelb");
    train_shape.wheel_objects[2].assign_text("ol_wheelc");
    train_shape.wheel_objects[3].assign_text("ol_wheeld");
}

engine::FilePath SchwarzkopfModernLoopingCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("schwarzkopfbogey_thriller");
}

engine::FilePath SchwarzkopfModernLoopingCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 1) {
        return engine::FilePath("frontcar");
    }
    if (car_index == 0) {
        return engine::FilePath("schwarzkopfzerocar_thriller");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("middlecar");
    }
    return engine::FilePath("rearcar");
}
}
