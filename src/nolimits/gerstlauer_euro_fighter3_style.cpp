#include "nolimits/gerstlauer_euro_fighter3_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <cstdint>

namespace nolimits {
void GerstlauerEuroFighter3Style::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void GerstlauerEuroFighter3Style::add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const {
    add_zierer_tower_car_edit_objects(this, stack, car, car_index, car_count);
}

bool GerstlauerEuroFighter3Style::apply_default_colors(CoasterStyleSettings* settings) const {
    CoasterStyle::apply_default_colors(settings);
    settings->car_color = 0xff00c7ff;
    settings->seat_color = 0xff2fd427;
    settings->harness_color = 0xff4b4b4b;
    settings->gear_color = 0xffe8da00;
    settings->chassis_color = 0xffe8da00;
    settings->accent_color = 0xff439cc7;
    settings->nylon_color = 0xff161616;
    settings->floor_color = 0xff24242b;
    return true;
}

engine::FilePath GerstlauerEuroFighter3Style::style_file_name() const {
    return engine::FilePath("base:data/coasterstyles/gerst_ef3/coasterstyle.xml");
}

void GerstlauerEuroFighter3Style::complete_loading() {
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

engine::FilePath GerstlauerEuroFighter3Style::car_modules_file_name(std::int32_t car_index, std::int32_t) const {
    if ((car_index & 1) != 0) {
        return engine::FilePath("rearcar_modules.xml");
    }
    return engine::FilePath("frontcar_modules.xml");
}

engine::FilePath GerstlauerEuroFighter3Style::gear_modules_file_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("bogie_modules.xml");
}
}
