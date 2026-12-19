#include "nolimits/station_gate_extents.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/section.hpp"
#include "nolimits/station_layout.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr auto GATE_ADJUSTMENT = -0.575;
}

void StationGateExtents::compute(StationLayout const* layout) {
    auto const* const section = layout->section;
    auto const* const coaster = section->coaster;
    auto const* const style = coaster->style.get();
    auto const& station = style->station;
    constexpr auto HALF = 0.5;
    auto const upper_extent = station.upper_width * HALF + station.post_x;
    auto const inner_extent = station.inner_width * HALF + 0x1.041894p-4;
    half_width = static_cast<float>(upper_extent < inner_extent ? inner_extent : upper_extent);
    thickness = 0.03f;
    auto const rear_reference = section->length(TrackTrace::station_spline);
    auto const rear_length = layout->section->length(TrackTrace::station_spline);
    auto const rear_cars = station.gate_car_count(layout->section->coaster->train_setup().cars_per_train) - 1;
    auto const rear_offset = rear_length * HALF + style->train_shape.station_center_distance;
    auto const rear_spread = station.gate_z_car_distance * static_cast<float>(rear_cars);
    auto const rear_distance = (rear_spread * HALF + rear_offset) + station.gate_z_front_offset;
    auto const rear_span = static_cast<float>(rear_reference - static_cast<float>(rear_distance));
    rear_z = static_cast<float>(rear_span + GATE_ADJUSTMENT);
    auto const front_length = layout->section->length(TrackTrace::station_spline);
    auto const front_car_count = station.gate_car_count(layout->section->coaster->train_setup().cars_per_train);
    auto const front_cars = front_car_count - 1;
    auto const front_offset = front_length * HALF + style->train_shape.station_center_distance;
    auto const front_spread = station.gate_z_car_distance * static_cast<float>(front_cars);
    auto const front_distance = (front_spread * HALF + front_offset) + station.gate_z_front_offset;
    auto front = static_cast<float>(front_distance);
    if (station.rows_per_front_car != 0) {
        front = static_cast<float>(static_cast<double>(station.rows_per_front_car - 1) * -0.9 + front);
    }
    for (auto car = 1; car < front_car_count; ++car) {
        front = front - station.gate_z_car_distance;
    }
    front_z = static_cast<float>(front + GATE_ADJUSTMENT);
    gate_x = static_cast<float>(station.upper_width * HALF + station.gate_x);
}
}
