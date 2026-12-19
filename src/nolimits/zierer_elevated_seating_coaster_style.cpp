#include "nolimits/zierer_elevated_seating_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"
#include "nolimits/coaster_style_car_modules.hpp"
#include "nolimits/track_slot_modules.hpp"

#include <cstdint>

namespace nolimits {
SlotModuleLists ZiererElevatedSeatingCoasterStyle::load_car_modules(engine::JobState* job_state, OptionNames const* options, std::int32_t car_index,
                                                                      std::int32_t car_count) const {
    SlotModuleLists lists;
    if (car_index == 0) {
        lists.load(*job_state, data_folder, engine::FilePath("esc_zerocar_modules.xml"), options);
        return lists;
    }
    if (car_count == 2) {
        lists.load(*job_state, data_folder, engine::FilePath("esc_singlecar_modules.xml"), options);
        if (car_index != 1) {
            return lists;
        }
    } else if (car_index == 1) {
        lists.load(*job_state, data_folder, engine::FilePath("esc_frontcar_modules.xml"), options);
    } else if (car_count - 1 == car_index) {
        lists.load(*job_state, data_folder, engine::FilePath("esc_rearcar_modules.xml"), options);
        return lists;
    } else {
        lists.load(*job_state, data_folder, engine::FilePath("esc_middlecar_modules.xml"), options);
        return lists;
    }
    auto& decal = lists.emplace_logo_decal();
    decal.uncompressed = true;
    decal.width = 0.29f;
    decal.height = 0.0725f;
    decal.set_frame({.x = 0.000019f, .y = 0.733637f, .z = -1.814123f}, {.x = -0.999981f, .y = -0.001945f, .z = -0.005781f},
                    {.x = -0.0061f, .y = 0.318931f, .z = 0.947758f}, {.x = -0.0f, .y = 0.947776f, .z = -0.318937f}, 0.005f);
    decal.diffuse_decal_mode = true;
    decal.alpha = 1.0f;
    return lists;
}

void ZiererElevatedSeatingCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath ZiererElevatedSeatingCoasterStyle::style_file_name() const {
    return engine::FilePath("zierer_esc_style.xml");
}

void ZiererElevatedSeatingCoasterStyle::complete_loading() {
    train_shape.has_accent_color = true;
}

engine::FilePath ZiererElevatedSeatingCoasterStyle::gear_modules_file_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 0) {
        return engine::FilePath("esc_frontbogie_modules.xml");
    }
    return engine::FilePath("esc_bogie_modules.xml");
}
}
