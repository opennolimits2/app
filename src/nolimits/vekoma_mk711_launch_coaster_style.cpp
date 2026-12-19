#include "nolimits/vekoma_mk711_launch_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <cstdint>

namespace nolimits {
void VekomaMK711LaunchCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void VekomaMK711LaunchCoasterStyle::add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const {
    add_vekoma_mk711_car_edit_objects(this, stack, car, car_index, car_count);
}

engine::FilePath VekomaMK711LaunchCoasterStyle::style_file_name() const {
    return engine::FilePath("vek_mk711/vek_mk711_launch_style.xml");
}
}
