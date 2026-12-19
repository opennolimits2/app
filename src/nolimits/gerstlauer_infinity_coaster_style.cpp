#include "nolimits/gerstlauer_infinity_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <cstdint>

namespace nolimits {
void GerstlauerInfinityCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath GerstlauerInfinityCoasterStyle::style_file_name() const {
    return engine::FilePath("gerst_infinity/coasterstyle_infinity.xml");
}

void GerstlauerInfinityCoasterStyle::complete_loading() {
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

engine::FilePath GerstlauerInfinityCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 1) {
        return engine::FilePath("gerst_IC_second");
    }
    if (car_index == 0) {
        return engine::FilePath("gerst_IC_first");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("gerst_IC_middle");
    }
    return engine::FilePath("gerst_IC_rear");
}

engine::FilePath GerstlauerInfinityCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("gerst_IC_bogie");
}
}
