#include "nolimits/band_m_floorless_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/section.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
void BandMFloorlessCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath BandMFloorlessCoasterStyle::style_file_name() const {
    return engine::FilePath("bandm_floorless/coasterstyle.xml");
}

engine::FilePath BandMFloorlessCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 0) {
        return engine::FilePath("floorlessfront");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("floorlessmiddle");
    }
    return engine::FilePath("floorlessrear");
}

engine::FilePath BandMFloorlessCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("bandm_bogiefloorless");
}

void BandMFloorlessCoasterStyle::station_platform_parts(std::int32_t car_count, std::vector<StationPlatformPart>& parts) const {
    auto const pair_count = (car_count + 1) / 2;
    auto const gear_offset = train_shape.a_steering.gear_offset_z;
    auto const clamped_count = car_count > 2 ? car_count : 2;
    auto const center_distance = train_shape.station_center_distance;
    parts.clear();
    parts.resize(pair_count);
    if (car_count < 1) {
        return;
    }
    auto const pair_offset = gear_offset + gear_offset;
    auto const platform_center = gear_offset * static_cast<double>(clamped_count - 1) * 0.5 + center_distance;
    auto const loop_end = static_cast<std::uint32_t>(pair_count > 1 ? pair_count : 1);
    auto& first = parts[0];
    first.removes_roll = true;
    first.distance_offset = pair_offset * -0.0 + platform_center;
    engine::FilePath first_name("base:data/stations/floorlessplatform/first_double");
    first.object_path.assign_moved(first_name);
    if (static_cast<std::uint32_t>(car_count) < 3) {
        return;
    }
    for (std::uint32_t index = 1; index != loop_end; ++index) {
        auto& part = parts[index];
        part.removes_roll = true;
        part.distance_offset = platform_center - static_cast<double>(index) * pair_offset;
        engine::FilePath norm_name("base:data/stations/floorlessplatform/norm_double");
        part.object_path.assign_moved(norm_name);
    }
}

void BandMFloorlessCoasterStyle::complete_loading() {
    station.platforms_per_car = true;
    station.platform_car_spacing = 1.524f;
    station.lower_platform_object = engine::FilePath("base:data/stations/floorlessplatform/BMfloorless_lowerplatform");
    station.raise_platform_object = engine::FilePath("base:data/stations/floorlessplatform/BMfloorless_raiseplatform");
}

bool BandMFloorlessCoasterStyle::is_brake_blocked(SectionSettings const* settings) const {
    return settings->type == SectionType::station;
}
}
