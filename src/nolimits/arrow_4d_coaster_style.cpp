#include "nolimits/arrow_4d_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/gear.hpp"

#include <cmath>
#include <cstdint>
#include <vector>

namespace nolimits {
void Arrow4DCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void Arrow4DCoasterStyle::complete_loading() {
    train_shape.flyer_type = FlyerType::arrow_4d_car;
    station.raise_platform_object = engine::FilePath("base:data/stations/4dplatform/4dplatform");
    station.lower_platform_object.assign(station.raise_platform_object);
    four_dimensional = true;
    four_dimensional_limited = true;
    four_dimensional_minimum_offset = -270.0;
    four_dimensional_maximum_offset = 270.0;
}

engine::FilePath Arrow4DCoasterStyle::style_file_name() const {
    return engine::FilePath("4d/coasterstyle.xml");
}

void Arrow4DCoasterStyle::apply_four_dimensional_rotation(double parameter, double center, engine::Matrix4x3rm<float>& frame) const {
    auto const limited = limit_four_dimensional_parameter(parameter, center);
    frame.rotate_locally_around_x(static_cast<float>(limited * -0.017453292519943295));
}

double Arrow4DCoasterStyle::mapped_four_dimensional_parameter(double parameter, double center) const {
    auto const offset = parameter - center;
    auto const scaled = std::fmin(offset, 270.0) * 0.0015925925925925925;
    auto const mapped = scaled + -0.4;
    if (offset > -270.0) {
        return mapped;
    }
    return -0.8300000000000001;
}

engine::FilePath Arrow4DCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("4D_gear");
}

engine::FilePath Arrow4DCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 0) {
        return engine::FilePath("4D_car_front");
    }
    if (car_count - 1 == car_index) {
        return engine::FilePath("4D_trailer");
    }
    if (car_count - 2 != car_index) {
        return engine::FilePath("4D_car_middle");
    }
    return engine::FilePath("4D_car_rear");
}

void Arrow4DCoasterStyle::station_platform_parts(std::int32_t car_count, std::vector<StationPlatformPart>& parts) const {
    auto const resize_count = car_count + 2;
    auto const gear_offset = train_shape.a_steering.gear_offset_z;
    auto const clamped_count = car_count > 1 ? car_count : 1;
    auto const center_distance = train_shape.station_center_distance;
    parts.clear();
    parts.resize(resize_count);
    if (car_count < -1) {
        return;
    }
    auto const platform_center = gear_offset * static_cast<double>(clamped_count) * 0.5 + center_distance;
    auto const loop_end = static_cast<std::uint32_t>(resize_count > 1 ? resize_count : 1);
    auto& first = parts.data()[0];
    first.removes_roll = true;
    first.distance_offset = gear_offset * -0.0 + platform_center;
    engine::FilePath front_name("base:data/stations/4dplatform/4D_platform_front");
    first.object_path.assign_moved(front_name);
    if (static_cast<std::uint32_t>(car_count) > 0x7ffffffdu) {
        return;
    }
    auto const lifter_index = static_cast<std::uint32_t>(car_count + 1);
    auto const rear_index = static_cast<std::uint32_t>(car_count);
    for (std::uint32_t index = 1; index != loop_end; ++index) {
        auto& part = parts.data()[index];
        part.removes_roll = true;
        part.distance_offset = platform_center - static_cast<double>(index) * gear_offset;
        if (index == lifter_index) {
            engine::FilePath lifter_name("base:data/stations/4dplatform/4D_platform_middle_lifter");
            part.object_path.assign_moved(lifter_name);
            part.distance_offset = 0.0;
        } else if (index == rear_index) {
            engine::FilePath rear_name("base:data/stations/4dplatform/4D_platform_rear");
            part.object_path.assign_moved(rear_name);
        } else {
            engine::FilePath middle_name("base:data/stations/4dplatform/4D_platform_middle");
            part.object_path.assign_moved(middle_name);
        }
    }
}

double Arrow4DCoasterStyle::four_dimensional_offset(double parameter, double center) {
    auto const delta = parameter - center;
    auto const scaled = std::fmin(delta, 270.0) * 0.0015925925925925925;
    auto const offset = scaled + -0.4;
    if (delta > -270.0) {
        return offset;
    }
    return -0.8300000000000001;
}
}
