#include "nolimits/vekoma_mk913_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_modules.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/track_slot_modules.hpp"

#include <cstdint>

namespace nolimits {
SlotModuleLists VekomaMK913CoasterStyle::load_car_modules(engine::JobState*, OptionNames const*, std::int32_t car_index,
                                                            std::int32_t car_count) const {
    SlotModuleLists lists;
    if (car_count - 1 == car_index) {
        lists.emplace_module(engine::FilePath("rear"));
        return lists;
    }
    lists.emplace_module(engine::FilePath("common"));
    lists.emplace_module(engine::FilePath("common_harness.lws"));
    if (car_count - 2 == car_index) {
        lists.emplace_module(engine::FilePath("rearspine"));
        return lists;
    }
    lists.emplace_module(engine::FilePath("frontspine"));
    return lists;
}

void VekomaMK913CoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

bool VekomaMK913CoasterStyle::apply_default_colors(CoasterStyleSettings* settings) const {
    CoasterStyle::apply_default_colors(settings);
    settings->chassis_color = 0xff3f3f3f;
    settings->car_color = 0xff5f280a;
    settings->seat_color = 0xff282828;
    settings->harness_color = 0xff282828;
    settings->gear_color = 0xff281f1e;
    settings->nylon_color = 0xff67715f;
    return true;
}

engine::FilePath VekomaMK913CoasterStyle::style_file_name() const {
    return engine::FilePath("vek_mk913_style.xml");
}

void VekomaMK913CoasterStyle::complete_loading() {
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

engine::FilePath VekomaMK913CoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("bogie.lws");
}
}
