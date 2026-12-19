#include "nolimits/band_m_dive_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_styles.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/section.hpp"

#include <cmath>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
engine::FilePath dive_platform_part_name(std::int32_t index) {
    if (index == 1) {
        return engine::FilePath("base:data/stations/diveplatform/diveplatform_middle");
    }
    if (index != 0) {
        return engine::FilePath("base:data/stations/diveplatform/diveplatform_rear");
    }
    return engine::FilePath("base:data/stations/diveplatform/diveplatform_front");
}
}

void BandMDiveCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath BandMDiveCoasterStyle::style_file_name() const {
    return engine::FilePath("divecoaster/coasterstyle.xml");
}

void BandMDiveCoasterStyle::complete_loading() {
    if (!style_variant) {
        name.append(" (without water scoops)");
        available_in_demo = false;
    }
    station.lower_platform_object = engine::FilePath("base:data/stations/diveplatform/Dive_lowerplatform");
    station.raise_platform_object = engine::FilePath("base:data/stations/diveplatform/Dive_raiseplatform");
}

SlotModuleLists BandMDiveCoasterStyle::load_car_modules(engine::JobState*, OptionNames const*, std::int32_t car_index, std::int32_t car_count) const {
    SlotModuleLists lists;
    if (car_index == 1) {
        lists.emplace_module(engine::FilePath("bmdivefrontcar"));
        return lists;
    }
    if (car_index == 0) {
        lists.emplace_module(engine::FilePath("bmdiveleadcar"));
        return lists;
    }
    if (car_count - 1 != car_index) {
        lists.emplace_module(engine::FilePath("bmdivefrontcar"));
        return lists;
    }
    lists.emplace_module(engine::FilePath("bmdiverearcar"));
    if (style_variant) {
        lists.emplace_module(engine::FilePath("bmdivescoops"));
        return lists;
    }
    lists.emplace_module(engine::FilePath("bmdivenoscoops"));
    return lists;
}

engine::FilePath BandMDiveCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("bmdivegear");
}

void BandMDiveCoasterStyle::station_platform_parts(std::int32_t car_count, std::vector<StationPlatformPart>& parts) const {
    auto const zero_gear_offset = train_shape.a_steering.zero_gear_offset_z;
    auto const gear_offset = train_shape.a_steering.gear_offset_z;
    auto const center_distance = train_shape.station_center_distance;
    auto const clamped_count = car_count > 2 ? car_count : 2;
    parts.clear();
    parts.resize(car_count);
    if (car_count < 1) {
        return;
    }
    auto const platform_center =
        (static_cast<double>(clamped_count - 2) * gear_offset + zero_gear_offset) * 0.5 + center_distance;
    for (std::int32_t index = 0; index < car_count; ++index) {
        auto const first_selector = index != 0 ? 1.0 : 0.0;
        auto const gear_steps = (index > 1 ? index : 1) - 1;
        auto& part = parts[index];
        part.removes_roll = true;
        part.distance_offset = platform_center - first_selector * zero_gear_offset - static_cast<double>(gear_steps) * gear_offset;
        part.object_path = dive_platform_part_name(index);
    }
}

bool BandMDiveCoasterStyle::is_slot_excluded(Segment const* segment, double distance, double offset) const {
    auto const* const section = segment->section;
    if (section->settings.type != SectionType::station) {
        return false;
    }
    auto const section_distance = section->distance_from_start(TrackTrace::center, distance);
    std::vector<StationPlatformPart> parts;
    station_platform_parts(segment->coaster->train_setup().cars_per_train, parts);
    if (parts.empty()) {
        return false;
    }
    auto const first_distance_offset = parts[0].distance_offset;
    auto const half_offset = offset * 0.5;
    auto const platform_distance = section->SectionOrSegment::length(TrackTrace::center) * 0.5 + first_distance_offset;
    auto const shifted_distance = platform_distance + 1.88;
    auto const separation = std::fabs(shifted_distance - section_distance);
    auto const tolerance = half_offset + 0.85;
    return separation < tolerance;
}
}
