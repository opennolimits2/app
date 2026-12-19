#include "nolimits/intamin_new_gen_launch_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"

#include <cstdint>

namespace nolimits {
void IntaminNewGenLaunchCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void IntaminNewGenLaunchCoasterStyle::add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const {
    add_intamin_hyper_car_edit_objects(this, stack, car, car_index, car_count);
}

engine::FilePath IntaminNewGenLaunchCoasterStyle::style_file_name() const {
    return engine::FilePath("int_newgen_launch/newgenstyle.xml");
}

void IntaminNewGenLaunchCoasterStyle::complete_loading() {
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

engine::FilePath IntaminNewGenLaunchCoasterStyle::car_modules_file_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 1) {
        if (car_count != 2) {
            return engine::FilePath("firstcar_modules.xml");
        }
        return engine::FilePath("firstsinglecar_modules.xml");
    }
    if (car_index == 0) {
        return engine::FilePath("zerocar_modules.xml");
    }
    if (car_index + 1 != car_count) {
        return engine::FilePath("middlecar_modules.xml");
    }
    return engine::FilePath("rearcar_modules.xml");
}

engine::FilePath IntaminNewGenLaunchCoasterStyle::gear_modules_file_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 0) {
        return engine::FilePath("firstbogie_modules.xml");
    }
    return engine::FilePath("bogie_modules.xml");
}
}
