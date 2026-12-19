#include "nolimits/maurer_s_wing_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/settings.hpp"

#include <cstdint>

namespace nolimits {
void MaurerSWingCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index,
                                                      std::uint64_t gear_count) const {
    add_gear_edit_objects_except_third_gears(stack, gear, gear_index, gear_count);
}

engine::FilePath MaurerSWingCoasterStyle::style_file_name() const {
    return engine::FilePath("maurer_wing_style.xml");
}

void MaurerSWingCoasterStyle::complete_loading() {
    CoasterStyle::complete_loading();
    train_shape.has_chassis_color = true;
}

engine::FilePath MaurerSWingCoasterStyle::car_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("maurer_wing_car");
}

engine::FilePath MaurerSWingCoasterStyle::gear_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index % 3 == 1) {
        return engine::FilePath("maurer_wing_bogie");
    }
    if (car_index % 3 != 0) {
        return {};
    }
    return engine::FilePath("maurer_wing_bogie");
}
}
