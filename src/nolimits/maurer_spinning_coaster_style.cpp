#include "nolimits/maurer_spinning_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/settings.hpp"

#include <cstdint>

namespace nolimits {
engine::FilePath MaurerSpinningCoasterStyle::style_file_name() const {
    return engine::FilePath("maurer_spinner/coasterstyle.xml");
}

void MaurerSpinningCoasterStyle::complete_loading() {
    train_shape.alternative_eye_offset = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    train_shape.alternative_eye_offset_used = true;
}

engine::FilePath MaurerSpinningCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t) const {
    if ((car_index & 1) != 0) {
        return engine::FilePath("maurer_spinner_car");
    }
    return engine::FilePath("maurer_spinner_chasis");
}

engine::FilePath MaurerSpinningCoasterStyle::gear_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index % 3 == 1) {
        return engine::FilePath("maurer_spinner_bogie");
    }
    if (car_index % 3 != 0) {
        return {};
    }
    return engine::FilePath("maurer_spinner_bogie");
}

void MaurerSpinningCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index,
                                                         std::uint64_t gear_count) const {
    add_gear_edit_objects_except_third_gears(stack, gear, gear_index, gear_count);
}
}
