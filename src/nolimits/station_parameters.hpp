#pragma once

#include "engine/file_path.hpp"
#include "nolimits/coaster_and_track_style_consts.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style.hpp"

#include <cstdint>

namespace nolimits {
struct StationParameters {
    engine::FilePath lower_platform_object;
    float lower_platform_offset = 0;
    engine::FilePath raise_platform_object;
    float raise_platform_offset = 0;
    engine::FilePath raised_seats_object;
    engine::FilePath lowered_seats_object;
    float x = 0;
    float y = 0;
    float ceiling_height = 0;
    float floor_height = 0;
    float upper_width = 0;
    float post_x = 0;
    float inner_height = 0;
    float inner_width = 0;
    float gate_z_front_offset = 0;
    float gate_z_car_distance = 0;
    float gate_x = 0;
    float platform_car_spacing = 0;
    float platform_center_offset = 0;
    std::uint8_t rows_per_car = 0;
    std::uint8_t rows_per_front_car = 0;
    std::uint8_t car_multiplier = 1;
    bool no_gates = false;
    bool no_fences = false;
    bool precise_parking = false;
    bool double_sided_entrance = false;
    bool no_rafter_crossbeam = false;
    bool platforms_per_car = false;
    bool gate_pivot_inner_side = false;

    std::int32_t gate_car_count(std::int32_t cars_per_train) const;
    void reset();
    void parse(engine::JobState const* job_state, engine::XMLTagElement const& element);
};
}
