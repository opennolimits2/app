#include "nolimits/vekoma_mk911_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_modules.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/track_slot_modules.hpp"

#include <cstdint>

namespace nolimits {
SlotModuleLists VekomaMK911CoasterStyle::load_car_modules(engine::JobState*, OptionNames const*, std::int32_t car_index, std::int32_t) const {
    SlotModuleLists lists;
    if (car_index == 0) {
        lists.emplace_module(engine::FilePath("zero"));
        return lists;
    }
    lists.emplace_module(engine::FilePath("car_common"));
    return lists;
}

void VekomaMK911CoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

bool VekomaMK911CoasterStyle::apply_default_colors(CoasterStyleSettings* settings) const {
    CoasterStyle::apply_default_colors(settings);
    settings->chassis_color = 0xff3f3f3f;
    settings->car_color = 0xff5f280a;
    settings->seat_color = 0xff282828;
    settings->harness_color = 0xff282828;
    settings->gear_color = 0xff281f1e;
    return true;
}

engine::FilePath VekomaMK911CoasterStyle::style_file_name() const {
    return engine::FilePath("vek_mk911_style.xml");
}

void VekomaMK911CoasterStyle::complete_loading() {
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

engine::FilePath VekomaMK911CoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("bogie");
}
}
