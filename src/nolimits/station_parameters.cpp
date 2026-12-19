#include "nolimits/station_parameters.hpp"

#include "engine/job_state.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/style_xml_flags.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace nolimits {
void StationParameters::reset() {
    lower_platform_object.text.clear();
    lower_platform_offset = 0.65f;
    raise_platform_object.text.clear();
    raise_platform_offset = 0.65f;
    raised_seats_object.text.clear();
    lowered_seats_object.text.clear();
    x = 0;
    y = 0;
    ceiling_height = 2.5f;
    floor_height = 0.1f;
    upper_width = 1.0f;
    post_x = 0.8f;
    inner_height = 1.0f;
    inner_width = 1.0f;
    gate_z_front_offset = 0.0f;
    gate_z_car_distance = 2.0f;
    gate_x = 0.8f;
    platform_car_spacing = 0;
    platform_center_offset = 0;
    rows_per_car = 2;
    rows_per_front_car = 2;
    car_multiplier = 1;
    no_gates = false;
    no_fences = false;
    precise_parking = false;
    double_sided_entrance = false;
    no_rafter_crossbeam = false;
    platforms_per_car = false;
    gate_pivot_inner_side = false;
}

std::int32_t StationParameters::gate_car_count(std::int32_t cars_per_train) const {
    return cars_per_train * car_multiplier;
}

void StationParameters::parse(engine::JobState const*, engine::XMLTagElement const& element) {
    reset();
    double value = 0;
    if (element.get_tag_double("x", value)) {
        x = static_cast<float>(value);
    }
    if (element.get_tag_double("y", value)) {
        y = static_cast<float>(value);
    }
    if (element.get_tag_double("ceilh", value)) {
        ceiling_height = std::fmax(static_cast<float>(value), 0.0f);
    }
    if (element.get_tag_double("upperw", value)) {
        upper_width = std::fmax(static_cast<float>(value), 0.0f);
    }
    if (element.get_tag_double("floorh", value)) {
        floor_height = std::fmax(static_cast<float>(value), 0.0f);
    }
    if (element.get_tag_double("innerh", value)) {
        inner_height = std::fmax(static_cast<float>(value), 0.0f);
    }
    if (element.get_tag_double("innerw", value)) {
        inner_width = std::fmax(static_cast<float>(value), 0.0f);
    }
    if (element.get_tag_double("postx", value)) {
        post_x = std::fmax(static_cast<float>(value), 0.0f);
    }
    read_flag(element, "nogates", no_gates);
    read_flag(element, "nofences", no_fences);
    read_flag(element, "noraftercrossbeam", no_rafter_crossbeam);
    read_flag(element, "preciseparking", precise_parking);
    read_flag(element, "doublesidedentrance", double_sided_entrance);
    std::int32_t count = 0;
    if (element.get_tag_int32("rowspercar", count)) {
        rows_per_car = static_cast<std::uint8_t>(std::clamp(count, 1, 255));
    }
    if (element.get_tag_int32("rowsperfrontcar", count)) {
        rows_per_front_car = static_cast<std::uint8_t>(std::clamp(count, 1, 255));
    }
    if (element.get_tag_int32("carmultiplier", count)) {
        car_multiplier = static_cast<std::uint8_t>(std::clamp(count, 1, 255));
    }
    if (element.get_tag_double("gatezfrontoffset", value)) {
        gate_z_front_offset = static_cast<float>(value);
    }
    if (element.get_tag_double("gatezcardist", value)) {
        gate_z_car_distance = static_cast<float>(value);
    }
    read_flag(element, "gatepivotinnerside", gate_pivot_inner_side);
    if (element.get_tag_double("gatex", value)) {
        gate_x = static_cast<float>(value);
    }
}
}
