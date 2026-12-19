#include "nolimits/ptc3_wooden_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <cstdint>

namespace nolimits {
void PTC3WoodenCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects_except_third_gears(stack, gear, gear_index, gear_count);
}

engine::FilePath PTC3WoodenCoasterStyle::style_file_name() const {
    return engine::FilePath("ptc/coasterstyle_ptc3.xml");
}

engine::FilePath PTC3WoodenCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 0) {
        return engine::FilePath("ptc3lead");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("ptc3middle");
    }
    return engine::FilePath("ptc3rear");
}

engine::FilePath PTC3WoodenCoasterStyle::gear_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index % 3 == 0) {
        return {};
    }
    if (car_index % 3 != 2) {
        return engine::FilePath("ptcgear");
    }
    return engine::FilePath("ptccoupler");
}

void PTC3WoodenCoasterStyle::complete_loading() {
    train_shape.apply_wooden_friction_parameters();
    train_shape.rolling_sound_type = RollingSoundType::wooden;
}
}
