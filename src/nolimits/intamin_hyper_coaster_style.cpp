#include "nolimits/intamin_hyper_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"

#include <cstdint>

namespace nolimits {
void IntaminHyperCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void IntaminHyperCoasterStyle::add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const {
    add_intamin_hyper_car_edit_objects(this, stack, car, car_index, car_count);
}

engine::FilePath IntaminHyperCoasterStyle::style_file_name() const {
    return engine::FilePath("int_hyper/coasterstyle.xml");
}

engine::FilePath IntaminHyperCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 1) {
        return engine::FilePath("inthyplead");
    }
    if (car_index == 0) {
        return engine::FilePath("inthypzero");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("inthypmiddle");
    }
    return engine::FilePath("inthyprear");
}

engine::FilePath IntaminHyperCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("inthypwheel");
}
}
