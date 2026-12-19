#include "nolimits/zierer_tower_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"
#include "nolimits/coaster_style_car_modules.hpp"
#include "nolimits/track_slot_modules.hpp"

#include <cstdint>

namespace nolimits {
SlotModuleLists ZiererTowerCoasterStyle::load_car_modules(engine::JobState* job_state, OptionNames const* options, std::int32_t car_index,
                                                            std::int32_t) const {
    SlotModuleLists lists;
    auto const rear = (car_index & 1) != 0;
    auto const has_chain_lift = options->has_chain_lift;
    if (rear) {
        if (!has_chain_lift) {
            lists.load(*job_state, data_folder, engine::FilePath("tower_rearcar_modules_with_lim.xml"), options);
        } else {
            lists.load(*job_state, data_folder, engine::FilePath("tower_rearcar_modules.xml"), options);
        }
    } else {
        if (!has_chain_lift) {
            lists.load(*job_state, data_folder, engine::FilePath("tower_frontcar_modules_with_lim.xml"), options);
        } else {
            lists.load(*job_state, data_folder, engine::FilePath("tower_frontcar_modules.xml"), options);
        }
    }
    auto& decal = lists.emplace_logo_decal();
    decal.uncompressed = true;
    decal.width = 0.65f;
    decal.height = 0.1625f;
    decal.set_frame({.x = 0.0f, .y = 0.519001f, .z = -1.101431f}, {.x = -1.0f, .y = 0.0f, .z = 0.0f}, {.x = 0.0f, .y = 0.0f, .z = 1.0f},
                    {.x = 0.0f, .y = 1.0f, .z = 0.0f}, 0.01f);
    decal.alpha = 0.95f;
    return lists;
}

void ZiererTowerCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void ZiererTowerCoasterStyle::add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const {
    add_zierer_tower_car_edit_objects(this, stack, car, car_index, car_count);
}

engine::FilePath ZiererTowerCoasterStyle::style_file_name() const {
    return engine::FilePath("zierer_towercoaster_style.xml");
}

void ZiererTowerCoasterStyle::complete_loading() {
    train_shape.ride_exit_offset = {.x = -0.3f, .y = 0.0f, .z = -1.6f};
    train_shape.has_accent_color = true;
}

engine::FilePath ZiererTowerCoasterStyle::gear_modules_file_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("tower_bogie_modules.xml");
}
}
