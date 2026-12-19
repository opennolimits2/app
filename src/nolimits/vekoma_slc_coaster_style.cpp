#include "nolimits/vekoma_slc_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
void VekomaSLCCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath VekomaSLCCoasterStyle::style_file_name() const {
    return engine::FilePath("vek_slc/coasterstyle.xml");
}

void VekomaSLCCoasterStyle::complete_loading() {
    station.lower_platform_object = engine::FilePath("base:data/stations/slcplatform/SLC_platform");
    station.raise_platform_object = station.lower_platform_object;
}

engine::FilePath VekomaSLCCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_count - 1 != car_index) {
        return engine::FilePath("inverted2seatcoupler");
    }
    return engine::FilePath("inverted2seatcouplerrear");
}

engine::FilePath VekomaSLCCoasterStyle::gear_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 0) {
        return engine::FilePath("inverted2seatlead");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("inverted2seatmiddle");
    }
    return engine::FilePath("inverted2seatrear");
}

void VekomaSLCCoasterStyle::station_platform_parts(std::int32_t car_count, std::vector<StationPlatformPart>& parts) const {
    auto const resize_count = car_count + 2;
    auto const clamped_count = car_count > 1 ? car_count : 1;
    auto const center_distance = train_shape.station_center_distance;
    parts.clear();
    parts.resize(resize_count);
    if (car_count < -1) {
        return;
    }
    auto const platform_center = static_cast<double>(clamped_count) * 1.5 * 0.5 + center_distance;
    auto const loop_end = static_cast<std::uint32_t>(resize_count > 1 ? resize_count : 1);
    auto& first = parts.data()[0];
    first.removes_roll = true;
    first.distance_offset = platform_center;
    engine::FilePath front_name("base:data/stations/slcplatform/slcplatform_front");
    first.object_path.assign_moved(front_name);
    if (static_cast<std::uint32_t>(car_count) > 0x7ffffffdu) {
        return;
    }
    auto const rear_index = static_cast<std::uint32_t>(car_count);
    auto const extra_index = static_cast<std::uint32_t>(car_count + 1);
    for (std::uint32_t index = 1; index != loop_end; ++index) {
        auto& part = parts.data()[index];
        part.removes_roll = true;
        part.distance_offset = static_cast<double>(index) * -1.5 + platform_center;
        if (index == rear_index) {
            engine::FilePath rear_name("base:data/stations/slcplatform/slcplatform_rear");
            part.object_path.assign_moved(rear_name);
        } else if (index == extra_index) {
            part.distance_offset = center_distance;
            engine::FilePath extra_name("base:data/stations/slcplatform/slcplatform_extra");
            part.object_path.assign_moved(extra_name);
        } else {
            engine::FilePath middle_name("base:data/stations/slcplatform/slcplatform_middle");
            part.object_path.assign_moved(middle_name);
        }
    }
}
}
