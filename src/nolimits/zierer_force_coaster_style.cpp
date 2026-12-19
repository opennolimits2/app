#include "nolimits/zierer_force_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"
#include "nolimits/coaster_style_car_modules.hpp"
#include "nolimits/track_slot_modules.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
SlotModuleLists ZiererForceCoasterStyle::load_car_modules(engine::JobState* job_state, OptionNames const* options, std::int32_t car_index,
                                                            std::int32_t) const {
    SlotModuleLists lists;
    if (car_index == 0) {
        return lists;
    }
    if (car_index != 1) {
        lists.load(*job_state, data_folder, engine::FilePath("force_rearcar_modules.xml"), options);
        return lists;
    }
    lists.load(*job_state, data_folder, engine::FilePath("force_frontcar_modules.xml"), options);
    auto& decal = lists.emplace_logo_decal();
    decal.uncompressed = true;
    decal.diffuse_decal_mode = true;
    decal.transform.rows = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, -0.005f}}};
    decal.width = 0.61f;
    decal.height = 0.1525f;
    decal.alpha = 1.0f;
    decal.mode = SlotDecalMode::mesh;
    engine::FilePath mesh("force_train/front_case_logo.lwo");
    decal.mesh.assign_moved(mesh);
    return lists;
}

void ZiererForceCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath ZiererForceCoasterStyle::style_file_name() const {
    return engine::FilePath("zierer_force_style.xml");
}

void ZiererForceCoasterStyle::complete_loading() {
    train_shape.has_accent_color = true;
}

engine::FilePath ZiererForceCoasterStyle::gear_modules_file_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 0) {
        return engine::FilePath("force_frontbogie_modules.xml");
    }
    return engine::FilePath("force_bogie_modules.xml");
}
}
