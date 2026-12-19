#include "nolimits/band_m_inverted_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/gear.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
void BandMInvertedCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath BandMInvertedCoasterStyle::style_file_name() const {
    return engine::FilePath("bandm_inverted/coasterstyle.xml");
}

engine::FilePath BandMInvertedCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 0) {
        return engine::FilePath("bminvertfront");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("bminvertmiddle");
    }
    return engine::FilePath("bminvertback");
}

engine::FilePath BandMInvertedCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("invertedbogey");
}

void BandMInvertedCoasterStyle::station_platform_parts(std::int32_t car_count, std::vector<StationPlatformPart>& parts) const {
    auto const gear_offset = train_shape.a_steering.gear_offset_z;
    auto const clamped_count = car_count > 2 ? car_count : 2;
    auto const center_distance = train_shape.station_center_distance;
    parts.clear();
    parts.resize(car_count + 1);
    if (car_count < 0) {
        return;
    }
    auto const platform_center = gear_offset * static_cast<double>(clamped_count - 1) * 0.5 + center_distance;
    auto const apply_transform = [](StationPlatformPart& part) {
        part.transform.rows[0] = {1.0f, 0.0f, 0.0f, 0.0f};
        part.transform.rows[1] = {0.0f, 1.0f, 0.0f, -0.4f};
        part.transform.rows[2] = {0.0f, 0.0f, 1.0f, 0.0f};
    };
    auto* first = parts.data();
    first->removes_roll = true;
    first->distance_offset = gear_offset * -0.0 + platform_center;
    engine::FilePath front_name("base:data/stations/invertedplatform/front");
    first->object_path.assign_moved(front_name);
    apply_transform(*first);
    if (car_count == 0) {
        return;
    }
    auto const motor_index = static_cast<std::uint32_t>(car_count);
    auto const rear_index = static_cast<std::uint32_t>(car_count - 1);
    auto const loop_end = static_cast<std::uint32_t>(car_count + 1);
    for (std::uint32_t index = 1; index != loop_end; ++index) {
        auto& part = parts.data()[index];
        part.removes_roll = true;
        part.distance_offset = platform_center - static_cast<double>(index) * gear_offset;
        if (index == motor_index) {
            engine::FilePath motor_name("base:data/stations/invertedplatform/motor");
            part.object_path.assign_moved(motor_name);
            part.distance_offset = 0.0;
        } else if (index == rear_index) {
            engine::FilePath rear_name("base:data/stations/invertedplatform/rear");
            part.object_path.assign_moved(rear_name);
        } else {
            engine::FilePath middle_name("base:data/stations/invertedplatform/middle");
            part.object_path.assign_moved(middle_name);
        }
        apply_transform(part);
    }
}

void BandMInvertedCoasterStyle::complete_loading() {
    station.raise_platform_object = engine::FilePath("base:data/stations/invertedplatform/BM_inverted_platform");
    station.lower_platform_object.assign(station.raise_platform_object);
    station.raise_platform_offset = 0.2f;
    station.lower_platform_offset = 0.2f;
}
}
