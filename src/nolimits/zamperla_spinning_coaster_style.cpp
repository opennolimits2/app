#include "nolimits/zamperla_spinning_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <cstdint>

namespace nolimits {
void ZamperlaSpinningCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_gear_edit_objects_except_third_gears(stack, gear, gear_index, gear_count);
}

engine::FilePath ZamperlaSpinningCoasterStyle::style_file_name() const {
    return engine::FilePath("zamperla_spinner/coasterstyle.xml");
}

void ZamperlaSpinningCoasterStyle::complete_loading() {
    train_shape.alternative_eye_offset = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    train_shape.alternative_eye_offset_used = true;
    train_shape.has_chassis_color = false;
}

engine::FilePath ZamperlaSpinningCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t) const {
    if ((car_index & 1) != 0) {
        return engine::FilePath("zamtwist_car");
    }
    return engine::FilePath("zamtwist_chassis");
}

engine::FilePath ZamperlaSpinningCoasterStyle::gear_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index % 3 != 2) {
        return engine::FilePath("zamtwist_wheels");
    }
    return engine::FilePath("coupler");
}
}
