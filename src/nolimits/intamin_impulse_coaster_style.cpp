#include "nolimits/intamin_impulse_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"

#include <cstdint>

namespace nolimits {
void IntaminImpulseCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath IntaminImpulseCoasterStyle::style_file_name() const {
    return engine::FilePath("int_impulse/coasterstyle.xml");
}

engine::FilePath IntaminImpulseCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("impulsewheels");
}

engine::FilePath IntaminImpulseCoasterStyle::car_modules_file_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 0) {
        return engine::FilePath("impulselead_modules.xml");
    }
    if (car_count - 2 == car_index) {
        return engine::FilePath("impulserear_modules.xml");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("impulsemiddle_modules.xml");
    }
    return engine::FilePath("impulsezero_modules.xml");
}
}
