#include "nolimits/gerstlauer_euro_fighter2_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <cstdint>

namespace nolimits {
void GerstlauerEuroFighter2Style::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void GerstlauerEuroFighter2Style::add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const {
    add_zierer_tower_car_edit_objects(this, stack, car, car_index, car_count);
}

engine::FilePath GerstlauerEuroFighter2Style::style_file_name() const {
    return engine::FilePath("eurofighter2/coasterstyle.xml");
}

void GerstlauerEuroFighter2Style::complete_loading() {
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

engine::FilePath GerstlauerEuroFighter2Style::car_object_name(std::int32_t car_index, std::int32_t) const {
    if ((car_index & 1) != 0) {
        return engine::FilePath("95dropback");
    }
    return engine::FilePath("95dropfront");
}

engine::FilePath GerstlauerEuroFighter2Style::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("95wheels");
}
}
