#include "nolimits/gerstlauer_airtime_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <cstdint>

namespace nolimits {
void GerstlauerAirtimeCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void GerstlauerAirtimeCoasterStyle::add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const {
    add_intamin_hyper_car_edit_objects(this, stack, car, car_index, car_count);
}

engine::FilePath GerstlauerAirtimeCoasterStyle::style_file_name() const {
    return engine::FilePath("gerst_ac/gerst_ac_style.xml");
}

void GerstlauerAirtimeCoasterStyle::complete_loading() {
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

engine::FilePath GerstlauerAirtimeCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("bogie.lws");
}

engine::FilePath GerstlauerAirtimeCoasterStyle::car_modules_file_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 1) {
        return engine::FilePath("frontcar_modules.xml");
    }
    if (car_index == 0) {
        return engine::FilePath("zerocar_modules.xml");
    }
    if (car_index + 1 != car_count) {
        return engine::FilePath("middlecar_modules.xml");
    }
    return engine::FilePath("rearcar_modules.xml");
}
}
