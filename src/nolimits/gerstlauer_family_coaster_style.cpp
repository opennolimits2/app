#include "nolimits/gerstlauer_family_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <cstdint>

namespace nolimits {
void GerstlauerFamilyCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath GerstlauerFamilyCoasterStyle::style_file_name() const {
    return engine::FilePath("gerst_family_style.xml");
}

engine::FilePath GerstlauerFamilyCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 1) {
        return engine::FilePath("gerst_FC_front");
    }
    if (car_index == 0) {
        return {};
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("gerst_FC_middle");
    }
    return engine::FilePath("gerst_FC_rear");
}

engine::FilePath GerstlauerFamilyCoasterStyle::gear_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 0) {
        return engine::FilePath("gerst_FC_bogie_lead");
    }
    return engine::FilePath("gerst_FC_bogie");
}
}
