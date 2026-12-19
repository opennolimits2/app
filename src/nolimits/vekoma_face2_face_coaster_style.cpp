#include "nolimits/vekoma_face2_face_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_trains.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
void VekomaFace2FaceCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath VekomaFace2FaceCoasterStyle::style_file_name() const {
    return engine::FilePath("vek_face2face/coasterstyle.xml");
}

void VekomaFace2FaceCoasterStyle::complete_loading() {
    station.lower_platform_object = engine::FilePath("base:data/stations/slcplatform/SLC_platform");
    station.raise_platform_object = station.lower_platform_object;
}

engine::FilePath VekomaFace2FaceCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    return engine::FilePath(car_count - 1 == car_index ? "invertigotrailer" : "invertigoleadcar");
}

engine::FilePath VekomaFace2FaceCoasterStyle::gear_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_count - 1 != car_index) {
        return engine::FilePath("invertigowheels");
    }
    return engine::FilePath("invertigowheels_trailer");
}

void VekomaFace2FaceCoasterStyle::station_platform_parts(std::int32_t car_count, std::vector<StationPlatformPart>& parts) const {
    auto const doubled_count = car_count + car_count;
    auto const rear_part_count = doubled_count + 1;
    auto const resize_count = doubled_count + 2;
    auto const clamped_count = car_count > 1 ? car_count : 1;
    auto const center_distance = train_shape.station_center_distance;
    parts.clear();
    parts.resize(resize_count);
    if (rear_part_count < 0) {
        return;
    }
    auto const platform_center = static_cast<double>(clamped_count) * 2.5 * 0.5 + center_distance;
    auto& first = parts.data()[0];
    first.removes_roll = true;
    auto const unsigned_count = static_cast<std::uint32_t>(car_count);
    if (car_count >= 0) {
        first.distance_offset = platform_center;
        engine::FilePath front_name("base:data/stations/slcplatform/slcplatform_front");
        first.object_path.assign_moved(front_name);
    } else if (unsigned_count + unsigned_count >= unsigned_count) {
        first.distance_offset = static_cast<double>(-car_count) * -2.5 + platform_center + 1.5;
        engine::FilePath extender_name("base:data/stations/slcplatform/slcplatform_middle_extender");
        first.object_path.assign_moved(extender_name);
    } else {
        first.distance_offset = center_distance;
        engine::FilePath extra_name("base:data/stations/slcplatform/slcplatform_extra");
        first.object_path.assign_moved(extra_name);
    }
    if (rear_part_count == 0) {
        return;
    }
    auto const rear_index = static_cast<std::uint64_t>(unsigned_count) - 1;
    auto const loop_end = static_cast<std::uint64_t>(static_cast<std::uint32_t>(resize_count)) - 1;
    for (std::uint64_t index = 0; index != loop_end; ++index) {
        auto& part = parts.data()[index + 1];
        part.removes_roll = true;
        auto const next = static_cast<std::int64_t>(index + 1);
        if (next <= static_cast<std::int64_t>(car_count)) {
            part.distance_offset = static_cast<double>(static_cast<std::int32_t>(next)) * -2.5 + platform_center;
            if (index == rear_index) {
                engine::FilePath rear_name("base:data/stations/slcplatform/slcplatform_rear");
                part.object_path.assign_moved(rear_name);
            } else {
                engine::FilePath middle_name("base:data/stations/slcplatform/slcplatform_middle");
                part.object_path.assign_moved(middle_name);
            }
            continue;
        }
        auto const relative = static_cast<std::int32_t>(static_cast<std::uint32_t>(-car_count) + static_cast<std::uint32_t>(index));
        if (relative >= car_count) {
            part.distance_offset = center_distance;
            engine::FilePath extra_name("base:data/stations/slcplatform/slcplatform_extra");
            part.object_path.assign_moved(extra_name);
            continue;
        }
        part.distance_offset = static_cast<double>(relative + 1) * -2.5 + platform_center + 1.5;
        engine::FilePath extender_name("base:data/stations/slcplatform/slcplatform_middle_extender");
        part.object_path.assign_moved(extender_name);
    }
}
}
