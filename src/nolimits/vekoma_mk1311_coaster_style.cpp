#include "nolimits/vekoma_mk1311_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <cstdint>

namespace nolimits {
void VekomaMK1311CoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath VekomaMK1311CoasterStyle::style_file_name() const {
    return engine::FilePath("vek_mk1311_style.xml");
}

void VekomaMK1311CoasterStyle::complete_loading() {
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

engine::FilePath VekomaMK1311CoasterStyle::car_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 1) {
        return engine::FilePath("front");
    }
    if (car_index != 0) {
        return engine::FilePath("middle");
    }
    return engine::FilePath("zero");
}

engine::FilePath VekomaMK1311CoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("bogie");
}
}
