#include "nolimits/coaster_style_settings.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui_skin.hpp"
#include "nolimits/car_setup.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
namespace {
constexpr std::size_t MAXIMUM_ENTRY_COUNT = 0x7ffffffe;

template <typename Entry, typename Index>
bool style_paths_equal(engine::FilePath const& first_path, std::vector<Entry> const& first_entries, engine::FilePath const& second_path,
                       std::vector<Entry> const& second_entries, Index Entry::*entry_index) {
    if (first_path.text != second_path.text) {
        return false;
    }
    if (first_entries.size() != second_entries.size()) {
        return false;
    }
    for (std::size_t index = 0; index != first_entries.size(); ++index) {
        if (first_entries[index].path.text != second_entries[index].path.text) {
            return false;
        }
        if (first_entries[index].*entry_index != second_entries[index].*entry_index) {
            return false;
        }
    }
    return true;
}

}

void CoasterStyleSettings::assign_defaults() {
    wireframe_color = 0xffff0000u;
    rail_color = 0xffffffffu;
    tie_color = 0xffffffffu;
    main_color = 0xffffffffu;
    support_color = 0xffffffffu;
    tunnel_color = 0xffffffffu;
    handrails_color = 0xffffffffu;
    catwalk_color = 0xffffffffu;
    internal_color = 0xff000000u;
    light_color = 0xff000000u;
    spine_color_scheme = 0;
    wear_type = WearType::middle;
    rail_type = 0;
    path.clear();
    entries.clear();
    color_set_mask = 0;
    car_color = 0xffffffffu;
    seat_color = 0xffffffffu;
    harness_color = 0xffffffffu;
    gear_color = 0xffffffffu;
    chassis_color = 0xffffffffu;
    accent_color = 0xffffffffu;
    second_accent_color = 0xffffffffu;
    nylon_color = 0xff85b0b7u;
    second_wheel_color = 0xff85b0b7u;
    floor_color = 0xff1e1e1eu;
}

CoasterStyleSettings::CoasterStyleSettings() {
    assign_defaults();
    text.clear();
    no_paint = false;
    no_paint_metal = false;
}

void CoasterStyleSettings::assign(CoasterStyleSettings const& source) {
    text = source.text;
    path.assign(source.path);
    if (this != &source) {
        entries.assign(source.entries.begin(), source.entries.end());
    }
    car_color = source.car_color;
    seat_color = source.seat_color;
    harness_color = source.harness_color;
    gear_color = source.gear_color;
    chassis_color = source.chassis_color;
    accent_color = source.accent_color;
    second_accent_color = source.second_accent_color;
    nylon_color = source.nylon_color;
    second_wheel_color = source.second_wheel_color;
    floor_color = source.floor_color;
    color_set_mask = source.color_set_mask;
    wireframe_color = source.wireframe_color;
    rail_color = source.rail_color;
    tie_color = source.tie_color;
    main_color = source.main_color;
    support_color = source.support_color;
    tunnel_color = source.tunnel_color;
    handrails_color = source.handrails_color;
    catwalk_color = source.catwalk_color;
    internal_color = source.internal_color;
    light_color = source.light_color;
    spine_color_scheme = source.spine_color_scheme;
    no_paint = source.no_paint;
    no_paint_metal = source.no_paint_metal;
    wear_type = source.wear_type;
    rail_type = source.rail_type;
}

void CoasterStyleSettings::reset() {
    assign_defaults();
    text.clear();
    no_paint = false;
}

bool CoasterStyleSettings::cores_equal(CoasterStyleSettings const& other) const {
    if (!style_paths_equal(path, entries, other.path, other.entries, &StylePathEntry::index)) {
        return false;
    }
    return car_color == other.car_color && seat_color == other.seat_color && harness_color == other.harness_color && gear_color == other.gear_color &&
           chassis_color == other.chassis_color && accent_color == other.accent_color && second_accent_color == other.second_accent_color &&
           nylon_color == other.nylon_color && second_wheel_color == other.second_wheel_color && floor_color == other.floor_color &&
           color_set_mask == other.color_set_mask;
}

void CoasterStyleSettings::apply_car_colors(CarSetup const& setup) {
    auto const take = [&](std::uint32_t& target, engine::PackedColor source, std::uint32_t part) {
        if ((setup.colors.enabled_colors & part) != 0) {
            target = source.channels;
        }
    };
    take(car_color, setup.colors.car, StyleColors::CAR);
    take(seat_color, setup.colors.seat, StyleColors::SEAT);
    take(harness_color, setup.colors.harness, StyleColors::HARNESS);
    take(gear_color, setup.colors.bogie, StyleColors::BOGIE);
    take(chassis_color, setup.colors.chassis, StyleColors::CHASSIS);
    take(accent_color, setup.colors.accent, StyleColors::ACCENT);
    take(second_accent_color, setup.colors.second_accent, StyleColors::SECOND_ACCENT);
    take(nylon_color, setup.colors.wheel, StyleColors::WHEEL);
    take(second_wheel_color, setup.colors.second_wheel, StyleColors::SECOND_WHEEL);
    take(floor_color, setup.colors.floor, StyleColors::FLOOR);
}

bool CarSetup::cores_equal(CarSetup const& other) const {
    if (!style_paths_equal(path, entries, other.path, other.entries, &IndividualCarEntry::value)) {
        return false;
    }
    return colors == other.colors;
}

bool CoasterStyleSettings::equals(CoasterStyleSettings const& other) const {
    if (wireframe_color != other.wireframe_color || rail_color != other.rail_color || tie_color != other.tie_color ||
        main_color != other.main_color || support_color != other.support_color || tunnel_color != other.tunnel_color ||
        handrails_color != other.handrails_color || catwalk_color != other.catwalk_color || internal_color != other.internal_color ||
        light_color != other.light_color || spine_color_scheme != other.spine_color_scheme) {
        return false;
    }
    if (wear_type != other.wear_type || rail_type != other.rail_type) {
        return false;
    }
    if (!cores_equal(other)) {
        return false;
    }
    if (no_paint != other.no_paint) {
        return false;
    }
    return text == other.text;
}

void CoasterStyleSettings::serialize(engine::SharedResourceKey& payload, bool with_entries) const {
    for (auto const* value : {&main_color, &rail_color, &tie_color, &support_color}) {
        payload.append(sizeof(std::uint32_t), value, false);
    }
    for (auto const* value : {&car_color, &seat_color, &harness_color, &gear_color, &chassis_color, &accent_color, &second_accent_color, &nylon_color,
                              &second_wheel_color, &floor_color}) {
        payload.append(sizeof(std::uint32_t), value, false);
    }
    for (auto const* value : {&tunnel_color, &handrails_color, &catwalk_color, &internal_color, &light_color}) {
        payload.append(sizeof(std::uint32_t), value, false);
    }
    payload.append(1, &no_paint, false);
    payload.append(text.size() + 1, text.c_str(), false);
    if (!with_entries) {
        return;
    }
    ASSERT(entries.size() < MAXIMUM_ENTRY_COUNT);
    auto const count = static_cast<std::uint32_t>(entries.size());
    payload.append(sizeof(count), &count, false);
    for (std::uint32_t index = 0; index != count; ++index) {
        auto const& entry = entries[index];
        payload.append(sizeof(std::int32_t), &entry.index, false);
        payload.append(entry.path.text.size() + 1, entry.path.text.c_str(), false);
    }
}
}
