#include "nolimits/vekoma_junior_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <cstdint>

namespace nolimits {
void VekomaJuniorCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath VekomaJuniorCoasterStyle::style_file_name() const {
    return engine::FilePath("vek_junior_style.xml");
}

engine::FilePath VekomaJuniorCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 1) {
        return engine::FilePath("vekomajuniorlead");
    }
    if (car_index != 0) {
        return engine::FilePath("vekomajuniorcar");
    }
    return {};
}

engine::FilePath VekomaJuniorCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("vekomajuniorgear");
}
}
