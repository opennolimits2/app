#include "nolimits/mack_launch_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"

#include <cstdint>

namespace nolimits {
void MackLaunchCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath MackLaunchCoasterStyle::style_file_name() const {
    return engine::FilePath("mack_launch/coasterstyle.xml");
}

void MackLaunchCoasterStyle::complete_loading() {
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

engine::FilePath MackLaunchCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 1) {
        return engine::FilePath("macklaunch_frontcar");
    }
    if (car_index == 0) {
        return engine::FilePath("macklaunch_leadcar");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("macklaunch_middlecar");
    }
    return engine::FilePath("macklaunch_rearcar");
}

engine::FilePath MackLaunchCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("macklaunch_gear");
}
}
