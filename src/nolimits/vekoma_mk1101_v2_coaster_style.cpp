#include "nolimits/vekoma_mk1101_v2_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <cstdint>

namespace nolimits {
void VekomaMK1101_V2_CoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

bool VekomaMK1101_V2_CoasterStyle::apply_default_colors(CoasterStyleSettings* settings) const {
    CoasterStyle::apply_default_colors(settings);
    settings->nylon_color = 0xffa7a6a2;
    return true;
}

engine::FilePath VekomaMK1101_V2_CoasterStyle::style_file_name() const {
    return engine::FilePath("vek_mk1101_v2/vek_mk1101_v2_style.xml");
}

void VekomaMK1101_V2_CoasterStyle::complete_loading() {
    if (style_variant) {
        name.append(" (No Logo)");
        preview.reduce_to_directory();
        preview.append_path(engine::FilePath("vek_mk1101_v2_nologo_preview.jpg"));
        car_textures.reduce_to_directory();
        car_textures.append_path(engine::FilePath("vekoma_mk1101_v2_nologo"));
    }
    train_shape.has_chassis_color = true;
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

engine::FilePath VekomaMK1101_V2_CoasterStyle::car_modules_file_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 1) {
        if (car_count != 2) {
            return engine::FilePath("frontcar_modules.xml");
        }
        return engine::FilePath("singlecar_modules.xml");
    }
    if (car_index == 0) {
        return engine::FilePath("zerocar_modules.xml");
    }
    if (car_index + 1 != car_count) {
        return engine::FilePath("middlecar_modules.xml");
    }
    return engine::FilePath("rearcar_modules.xml");
}

engine::FilePath VekomaMK1101_V2_CoasterStyle::gear_modules_file_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 0) {
        return engine::FilePath("zerobogie_modules.xml");
    }
    return engine::FilePath("bogie_modules.xml");
}
}
