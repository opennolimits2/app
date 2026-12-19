#include "nolimits/corkscrew_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/car.hpp"
#include "nolimits/gear.hpp"

#include <cstdint>

namespace nolimits {
void CorkscrewCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath CorkscrewCoasterStyle::style_file_name() const {
    return engine::FilePath("corkscrew/coasterstyle.xml");
}

engine::FilePath CorkscrewCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("corkscrewwheels");
}

engine::FilePath CorkscrewCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 0) {
        return engine::FilePath("corkscrewlead");
    }
    if (car_count - 2 == car_index) {
        return engine::FilePath("corkscrewrear");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("corkscrewmiddle");
    }
    return engine::FilePath("corkscrewtrailer");
}
}
