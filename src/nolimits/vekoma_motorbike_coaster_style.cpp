#include "nolimits/vekoma_motorbike_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <cstdint>

namespace nolimits {
void VekomaMotorbikeCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath VekomaMotorbikeCoasterStyle::style_file_name() const {
    return engine::FilePath("vek_motorbike/coasterstyle.xml");
}

engine::FilePath VekomaMotorbikeCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_count - 1 != car_index) {
        return engine::FilePath("vkmotorbikecar");
    }
    return engine::FilePath("vkmotorbiketrailer");
}

engine::FilePath VekomaMotorbikeCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("vkmotorbikewheels");
}
}
