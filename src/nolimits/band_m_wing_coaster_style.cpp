#include "nolimits/band_m_wing_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/section.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
void BandMWingCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void BandMWingCoasterStyle::station_platform_parts(std::int32_t car_count, std::vector<StationPlatformPart>& parts) const {
    auto const gear_offset = train_shape.a_steering.gear_offset_z;
    auto const clamped_count = car_count > 2 ? car_count : 2;
    auto const center_distance = train_shape.station_center_distance;
    parts.clear();
    parts.resize(car_count);
    if (car_count < 1) {
        return;
    }
    auto const platform_center = gear_offset * static_cast<double>(clamped_count - 1) * 0.5 + center_distance;
    auto& first = parts[0];
    first.removes_roll = true;
    first.distance_offset = gear_offset * -0.0 + platform_center;
    engine::FilePath front_name("base:data/stations/bmwingstation/bmwing_station_front");
    first.object_path.assign_moved(front_name);
    for (std::int32_t index = 1; index < car_count; ++index) {
        auto& part = parts[index];
        part.removes_roll = true;
        part.distance_offset = platform_center - static_cast<double>(index) * gear_offset;
        engine::FilePath repeat_name("base:data/stations/bmwingstation/bmwing_station_repeat");
        part.object_path.assign_moved(repeat_name);
    }
}

void BandMWingCoasterStyle::complete_loading() {
    station.platforms_per_car = true;
    station.platform_car_spacing = 2.34f;
    station.platform_center_offset = -1.2f;
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

bool BandMWingCoasterStyle::is_brake_blocked(SectionSettings const* settings) const {
    return settings->type == SectionType::station;
}

engine::FilePath BandMWingCoasterStyle::style_file_name() const {
    return engine::FilePath("bandm_wing/coasterstyle.xml");
}

engine::FilePath BandMWingCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 0) {
        return engine::FilePath("bmwing_front");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("bmwing_middle");
    }
    return engine::FilePath("bmwing_rear");
}

engine::FilePath BandMWingCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("bmwing_bogey");
}
}
