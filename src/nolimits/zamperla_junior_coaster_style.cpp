#include "nolimits/zamperla_junior_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_modules.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/track_slot_modules.hpp"

#include <cstdint>

namespace nolimits {
SlotModuleLists ZamperlaJuniorCoasterStyle::load_car_modules(engine::JobState*, OptionNames const*, std::int32_t car_index,
                                                               std::int32_t car_count) const {
    SlotModuleLists lists;
    if (car_index == 0) {
        return lists;
    }
    lists.emplace_module(engine::FilePath("zamjr_commoncar"));
    if (car_index == 1) {
        lists.emplace_module(engine::FilePath("zamjr_front_cartop"));
        lists.emplace_module(engine::FilePath("zamjr_leadcoupler"), {.x = 0, .y = 0, .z = -1.25f});
        lists.emplace_module(engine::FilePath("zamjr_rearcoupler"));
        return lists;
    }
    lists.emplace_module(engine::FilePath("zamjr_trailing_cartop"));
    lists.emplace_module(engine::FilePath("zamjr_frontcoupler"));
    if (car_count - 1 == car_index) {
        return lists;
    }
    lists.emplace_module(engine::FilePath("zamjr_rearcoupler"));
    return lists;
}

SlotModuleLists ZamperlaJuniorCoasterStyle::load_gear_modules(engine::JobState*, OptionNames const*, std::int32_t gear_index,
                                                                std::int32_t) const {
    SlotModuleLists lists;
    lists.emplace_module(engine::FilePath("zamjr_bogie"));
    if (gear_index != 0) {
        lists.emplace_module(engine::FilePath("zamjr_bogie_balance_wheels"));
    }
    return lists;
}

void ZamperlaJuniorCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath ZamperlaJuniorCoasterStyle::style_file_name() const {
    return engine::FilePath("zamperla_junior_style.xml");
}
}
