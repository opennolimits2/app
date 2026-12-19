#include "nolimits/band_m_flyer_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/gear.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
void BandMFlyerCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void BandMFlyerCoasterStyle::station_seat_locker_parts(std::int32_t car_count, std::vector<StationSeatLockerPart>& parts) const {
    auto const clamped_count = car_count > 2 ? car_count : 2;
    auto const gear_offset = train_shape.a_steering.gear_offset_z;
    auto const span = gear_offset * static_cast<double>(clamped_count - 1);
    auto const center_distance = train_shape.station_center_distance;
    parts.clear();
    parts.reserve(static_cast<std::size_t>(clamped_count + 1));
    auto const last_index = (car_count + 1) / 2 - 1;
    auto const platform_center = span * 0.5 + center_distance;
    auto& first = parts.emplace_back();
    first.distance_offset = gear_offset * -0.0 + platform_center;
    engine::FilePath front_name("base:data/stations/bmflyerhardware/BMflyer_station_front");
    first.object_path.assign_moved(front_name);
    for (std::int32_t index = 1; index != clamped_count + 1; ++index) {
        auto& part = parts.emplace_back();
        auto const offset_from_end = index - clamped_count;
        auto const factor_index = offset_from_end == 0 ? last_index : index;
        part.distance_offset = platform_center - static_cast<double>(factor_index) * gear_offset;
        if (offset_from_end == 0) {
            engine::FilePath motor_name("base:data/stations/bmflyerhardware/BMflyer_station_motor");
            part.object_path.assign_moved(motor_name);
        } else if (offset_from_end == -1) {
            engine::FilePath rear_name("base:data/stations/bmflyerhardware/BMflyer_station_rear");
            part.object_path.assign_moved(rear_name);
        } else {
            engine::FilePath middle_name("base:data/stations/bmflyerhardware/BMflyer_station_middle");
            part.object_path.assign_moved(middle_name);
        }
    }
}

void BandMFlyerCoasterStyle::complete_loading() {
    train_shape.flyer_type = FlyerType::band_m_flyer;
    train_shape.flyer_car_parameters.origin = {-0.814, -0.547};
    train_shape.flyer_car_parameters.tilting_duration = 8.633f;
    train_shape.flyer_car_parameters.untilting_duration = 8.633f;
    train_shape.flyer_car_parameters.tilting_rate = 1.0 / 8.633f;
    train_shape.flyer_car_parameters.untilting_rate = 1.0 / 8.633f;
    has_flyer_car_ride_control = true;
    station.raised_seats_object = engine::FilePath("base:data/stations/bmflyerhardware/BMflyer_station_raiseseats_norm");
    station.lowered_seats_object = engine::FilePath("base:data/stations/bmflyerhardware/BMflyer_station_lowerseats_norm");
}

engine::FilePath BandMFlyerCoasterStyle::style_file_name() const {
    return engine::FilePath("bandm_flyer/coasterstyle.xml");
}

engine::FilePath BandMFlyerCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 0) {
        return engine::FilePath("bmflyer_frontcar");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("bmflyer_middlecar");
    }
    return engine::FilePath("bmflyer_rearcar");
}

engine::FilePath BandMFlyerCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("bmflyer_bogey");
}
}
