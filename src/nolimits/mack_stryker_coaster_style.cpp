#include "nolimits/mack_stryker_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"

#include <cstdint>

namespace nolimits {
void MackStrykerCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath MackStrykerCoasterStyle::style_file_name() const {
    return engine::FilePath("base:data/coasterstyles/mack_stryker/mack_stryker_style.xml");
}

void MackStrykerCoasterStyle::complete_loading() {
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

engine::FilePath MackStrykerCoasterStyle::car_modules_file_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 1) {
        if (car_count != 2) {
            return engine::FilePath("secondcar_modules.xml");
        }
        return engine::FilePath("secondsinglecar_modules.xml");
    }
    if (car_index == 0) {
        return engine::FilePath("firstcar_modules.xml");
    }
    if (car_index + 1 != car_count) {
        return engine::FilePath("middlecar_modules.xml");
    }
    return engine::FilePath("rearcar_modules.xml");
}

engine::FilePath MackStrykerCoasterStyle::gear_modules_file_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("bogie_modules.xml");
}
}
