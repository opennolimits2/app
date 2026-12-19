#include "nolimits/final_render_station.hpp"

#include "engine/intrusive_pointer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/section.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track_segmentation.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {

std::int32_t station_stairs(Terrain const* terrain, engine::Vector3<float> const& start, engine::Vector3<float> const& direction, engine::Vector3<float>& end,
                            float& adjusted_step_height, float step_length, float width, float step_height) {
    auto x = start.x;
    auto y = start.y;
    auto z = start.z;
    engine::Vector3<float> const up = {.x = 0, .y = 1, .z = 0};
    engine::Vector3<float> crossed;
    engine::cross_dispatched(up, direction, crossed);
    auto const side = engine::normalized(crossed);
    auto const tolerance = step_height * 1.15f;
    auto const half_width = width * 0.5f;
    auto const ground_height = [terrain](float probe_x, float probe_z) {
        engine::Vector3<float> probe = {.x = probe_x, .y = 0, .z = probe_z};
        engine::Vector3<float> normal;
        terrain->height_and_normal_at(probe, normal, false);
        return probe.y;
    };
    std::int32_t count = 1;
    auto largest_gap = 0.0f;
    for (;;) {
        auto const center_limit = tolerance + ground_height(x, z);
        auto const center_gap = center_limit - y;
        auto const gap = largest_gap < center_gap && y < center_limit ? center_gap : largest_gap;
        auto const offset_x = half_width * side.x;
        auto const offset_y = half_width * side.y;
        auto const offset_z = half_width * side.z;
        auto const left_y = y + offset_y;
        auto const left_limit = tolerance + ground_height(x + offset_x, z + offset_z);
        auto const left_gap = left_limit - left_y;
        auto const side_gap = gap < left_gap && left_y < left_limit ? left_gap : gap;
        auto const right_y = y - offset_y;
        auto const right_limit = tolerance + ground_height(x - offset_x, z - offset_z);
        if (right_y < right_limit) {
            auto const right_gap = right_limit - right_y;
            largest_gap = side_gap < right_gap ? right_gap : side_gap;
            break;
        }
        if (left_y < left_limit || y < center_limit) {
            largest_gap = side_gap;
            break;
        }
        largest_gap = side_gap;
        auto const step_x = direction.x * step_length;
        auto const step_y = direction.y * step_length;
        auto const step_z = direction.z * step_length;
        x = x + step_x;
        auto const raised = y + step_y;
        y = raised - step_height;
        z = z + step_z;
        ++count;
    }
    end = {.x = x, .y = y, .z = z};
    auto result_height = step_height;
    if (count >= 2) {
        auto const reduced = step_height - largest_gap / static_cast<float>(count - 1);
        auto const half_step = step_height * 0.5f;
        result_height = reduced < half_step ? half_step : reduced;
    }
    adjusted_step_height = result_height;
    return count;
}

bool station_with_same_option(NLSection const* candidate, NLSection const* section) {
    return candidate->settings.type == SectionType::station &&
           candidate->settings.station_display == section->settings.station_display;
}

void station_neighbor_matches(NLSection const* section, bool* previous_matches, bool* next_matches) {
    *previous_matches = false;
    *next_matches = false;
    auto const& sections = section->track()->segmentation()->sections;
    auto const count = static_cast<std::int64_t>(static_cast<std::uint32_t>(sections.size()));
    if (count < 1) {
        return;
    }
    if (sections[0] == section && count - 1 >= 1 && station_with_same_option(sections[1], section)) {
        *next_matches = true;
    }
    if (count - 1 == 0) {
        return;
    }
    for (std::int64_t index = 0; index + 1 < count; ++index) {
        auto const position = static_cast<std::size_t>(index);
        if (sections[position + 1] != section) {
            continue;
        }
        if (station_with_same_option(sections[position], section)) {
            *previous_matches = true;
        }
        if (index + 1 < count - 1 && station_with_same_option(sections[position + 2], section)) {
            *next_matches = true;
        }
    }
}
}
