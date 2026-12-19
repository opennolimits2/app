#include "nolimits/zamperla_moto_gp_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <cstdint>

namespace nolimits {
void ZamperlaMotoGPCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath ZamperlaMotoGPCoasterStyle::style_file_name() const {
    return engine::FilePath("zamperla_motogp_style.xml");
}

void ZamperlaMotoGPCoasterStyle::complete_loading() {
    train_shape.has_chassis_color = false;
}

engine::FilePath ZamperlaMotoGPCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 0) {
        return engine::FilePath("motogpfrontcar_red");
    }
    if (car_count - 1 == car_index) {
        return engine::FilePath("motogptrailer");
    }
    if (car_count - 2 == car_index) {
        return engine::FilePath("motogprearcar_white");
    }
    auto const color_index = car_index % 4;
    if (color_index == 1) {
        return engine::FilePath("motogpmidcar_green");
    }
    if (color_index == 2) {
        return engine::FilePath("motogpmidcar_orange");
    }
    if (color_index == 3) {
        return engine::FilePath("motogpmidcar_yellow");
    }
    return engine::FilePath("motogpmidcar_blue");
}

engine::FilePath ZamperlaMotoGPCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("motogpwheels");
}
}
