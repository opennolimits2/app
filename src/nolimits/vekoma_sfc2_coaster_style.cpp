#include "nolimits/vekoma_sfc2_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <cstdint>

namespace nolimits {
void VekomaSFC2CoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath VekomaSFC2CoasterStyle::style_file_name() const {
    return engine::FilePath("vek_sfc2_style.xml");
}

void VekomaSFC2CoasterStyle::complete_loading() {
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

engine::FilePath VekomaSFC2CoasterStyle::car_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 0) {
        return engine::FilePath("sfc_2_front");
    }
    return engine::FilePath("sfc_2_car");
}

engine::FilePath VekomaSFC2CoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("sfc_2_wheels");
}
}
