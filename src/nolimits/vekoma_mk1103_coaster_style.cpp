#include "nolimits/vekoma_mk1103_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <cstdint>

namespace nolimits {
void VekomaMK1103CoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

bool VekomaMK1103CoasterStyle::apply_default_colors(CoasterStyleSettings* settings) const {
    CoasterStyle::apply_default_colors(settings);
    settings->chassis_color = 0xff464646;
    settings->accent_color = 0xff2f7ba6;
    settings->nylon_color = 0xff2e2e2e;
    settings->floor_color = 0xff4f4d4c;
    settings->car_color = 0xff8e8c8b;
    settings->seat_color = 0xff141414;
    settings->harness_color = 0xff141414;
    settings->gear_color = 0xff464646;
    return true;
}

engine::FilePath VekomaMK1103CoasterStyle::style_file_name() const {
    return engine::FilePath("base:data/coasterstyles/vek_mk1103/coasterstyle.xml");
}

void VekomaMK1103CoasterStyle::complete_loading() {
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

engine::FilePath VekomaMK1103CoasterStyle::car_modules_file_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 1) {
        return engine::FilePath("frontcar_modules.xml");
    }
    if (car_index != 0) {
        return engine::FilePath("middlecar_modules.xml");
    }
    return engine::FilePath("zerocar_modules.xml");
}

engine::FilePath VekomaMK1103CoasterStyle::gear_modules_file_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("bogie_modules.xml");
}
}
