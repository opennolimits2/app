#include "nolimits/arrow_suspended_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/car.hpp"
#include "nolimits/gear.hpp"

#include <cstdint>

namespace nolimits {
void ArrowSuspendedCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath ArrowSuspendedCoasterStyle::style_file_name() const {
    return engine::FilePath("suspended/coasterstyle.xml");
}

engine::FilePath ArrowSuspendedCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("suspended_gear");
}

engine::FilePath ArrowSuspendedCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 1) {
        return engine::FilePath("suspended_car_front");
    }
    if (car_index != 0) {
        return engine::FilePath("suspended_car");
    }
    return engine::FilePath("suspended_car_lead");
}

void ArrowSuspendedCoasterStyle::complete_loading() {
    train_shape.flyer_type = FlyerType::swinging_car;
    train_shape.swinging_car_parameters[0] = -0.4;
    train_shape.swinging_car_parameters[1] = 1.4;
}
}
