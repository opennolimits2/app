#include "nolimits/track_tunnel.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/ref_object_list.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track_end_connection.hpp"
#include "nolimits/various_types.hpp"

#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {
bool is_virtual_tunnel(TunnelType type) {
    return type == TunnelType::virtual_tunnel || type == TunnelType::virtual_tunnel_without_sound;
}

}

TunnelType Segment::effective_tunnel_state(TunnelSurroundings surroundings) const {
    auto const state = settings.tunnel;
    if (state == TunnelType::none) {
        return TunnelType::none;
    }
    if (surroundings == TunnelSurroundings::special_track) {
        return TunnelType::virtual_tunnel_without_sound;
    }
    if (surroundings != TunnelSurroundings::station) {
        return state;
    }
    return is_virtual_tunnel(state) ? state : TunnelType::virtual_tunnel;
}

namespace {

bool boundary_segment_ends_in_portal(CustomTrack const* custom_track, bool last) {
    auto const& segments = custom_track->segmentation.segments;
    if (segments.empty()) {
        return false;
    }
    auto const state = last ? segments.back()->settings.tunnel : segments.front()->settings.tunnel;
    return is_virtual_tunnel(state);
}

}

TunnelSurroundings segment_tunnel_surroundings(Segment const* segment) {
    if (segment == nullptr) {
        return TunnelSurroundings::open_track;
    }
    if (segment->track()->special_track() != nullptr) {
        return TunnelSurroundings::special_track;
    }
    return segment->section->settings.type == SectionType::station ? TunnelSurroundings::station : TunnelSurroundings::open_track;
}

void Track::apply_tunnel_sky_light(bool fully_enclosed, double tunnel_length, double offset, double run_length, double start_coord, double end_coord,
                                     float start_area, float end_area) const {
    auto* const tunneled_track = const_cast<CustomTrack*>(custom_track());
    if (tunneled_track == nullptr) {
        auto* const unlit_branch_track = const_cast<BranchTrack*>(branch_track());
        if (unlit_branch_track != nullptr) {
            unlit_branch_track->sky_light_factor = 0;
        }
        return;
    }
    if (!(run_length >= 0x1p-22)) {
        return;
    }
    auto const step_count = step_point_count();
    if (step_count == 0) {
        return;
    }
    auto& step_points = tunneled_track->step_points;
    auto const store = [&](std::uint64_t index, float value) {
        ASSERT_VECTOR_INDEX(index, step_points.size());
        step_points[index].sky_light_factor = value;
    };
    if (is_closed_circuit() && fully_enclosed) {
        if (step_count < 1) {
            return;
        }
        for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(step_count); ++index) {
            store(index, 0.0f);
        }
        return;
    }
    auto first = StepCoord{.value = start_coord}.floor();
    auto last = StepCoord{.value = end_coord}.ceiling();
    if (start_coord >= end_coord && first < last) {
        first = StepCoord{.value = start_coord}.rounded();
    }
    auto const final_index = step_count - 1;
    first = first > 0 ? std::min(first, final_index) : 0;
    last = last > 0 ? std::min(last, final_index) : 0;
    auto const previous = previous_end_connection();
    if (previous.special_track != nullptr && first == 0) {
        if (previous.special_track->any_branch_segment_tunneled()) {
            start_area = 0;
        }
    } else if (first == 0 && !is_closed_circuit() && boundary_segment_ends_in_portal(tunneled_track, false)) {
        start_area = 0;
    }
    auto const next = next_end_connection();
    if (next.special_track != nullptr && last == final_index) {
        if (next.special_track->any_branch_segment_tunneled()) {
            end_area = 0;
        }
    } else if (last == final_index && boundary_segment_ends_in_portal(tunneled_track, true)) {
        end_area = 0;
    }
    auto const total = last < first && is_closed_circuit() ? step_count : 1;
    auto const point_count = last + total - first;
    if (point_count - 1 < 0) {
        return;
    }
    auto const divisor = static_cast<double>(point_count - 1);
    auto const tunnel_length_single = static_cast<float>(tunnel_length);
    auto const portal_light = [](float area, float distance) {
        auto const radius = std::sqrt(area / 3.14159274f) * 0.3f;
        auto const radius_squared = radius * radius;
        auto const distance_squared = distance * distance;
        auto const sum = distance_squared + radius_squared;
        return radius / std::sqrt(sum);
    };
    for (std::int32_t position = 0; position != point_count; ++position) {
        auto distance = offset;
        if (point_count != 1) {
            auto const fraction = static_cast<double>(position) / divisor;
            distance = run_length * fraction + offset;
        }
        auto const slot = (first + position) % step_count;
        auto const distance_single = static_cast<float>(distance);
        auto start_portal = 0.0f;
        auto end_portal = 0.0f;
        if (!fully_enclosed) {
            if (start_area > 0) {
                start_portal = portal_light(start_area, distance_single);
            }
            if (end_area > 0) {
                end_portal = portal_light(end_area, tunnel_length_single - distance_single);
            }
        }
        auto const portal_sum = start_portal + end_portal;
        auto const limited = std::fmin(portal_sum, 1.0f);
        store(static_cast<std::uint64_t>(static_cast<std::int64_t>(slot)), portal_sum > 0 ? limited : 0.0f);
    }
}

void CoasterIntern::build_concrete_tunnel_piece(engine::JobState* job_state, PathTable* table, Track const* track, TunnelParameters const* parameters,
                                                  CoasterStyleSettings const* settings, std::uint32_t* flags, RefObjectList* list, std::int32_t tunnel_index,
                                                  TunnelType type, double piece_length, double start_position, double end_position, double offset_in_run,
                                                  double run_length) {
    engine::FilePath start_path;
    engine::FilePath middle_path;
    engine::FilePath end_path;
    engine::FilePath cutout_path;
    auto const original_flags = *flags;
    *flags = original_flags | 0x20;
    float center_x;
    float center_y;
    float width;
    float height;
    auto const round_variant = is_virtual_tunnel(type);
    if (round_variant || type == TunnelType::round_concrete) {
        if (round_variant) {
            *flags = original_flags | 0xa0;
        }
        if ((*flags & 0x10) == 0) {
            *flags |= 0x8;
        }
        start_path = engine::FilePath("base:data/coaster/concretetunnel/round_start.lwo");
        middle_path = engine::FilePath("base:data/coaster/concretetunnel/round_middle.lwo");
        end_path = engine::FilePath("base:data/coaster/concretetunnel/round_end.lwo");
        cutout_path = engine::FilePath("base:data/coaster/concretetunnel/round_middle_intersector.lwo");
        width = parameters->round_radius + parameters->round_radius;
        height = width;
        center_x = parameters->round_center_x;
        center_y = parameters->round_center_y;
    } else {
        start_path = engine::FilePath("base:data/coaster/concretetunnel/rect_start.lwo");
        middle_path = engine::FilePath("base:data/coaster/concretetunnel/rect_middle.lwo");
        end_path = engine::FilePath("base:data/coaster/concretetunnel/rect_end.lwo");
        cutout_path = engine::FilePath("base:data/coaster/concretetunnel/rect_middle_intersector.lwo");
        width = parameters->rect_width;
        height = parameters->rect_height;
        if ((*flags & 0x50) == 0) {
            *flags |= 0x8;
        }
        center_x = parameters->rect_center_x;
        center_y = parameters->rect_center_y;
    }
    auto const flags_copy = *flags;
    build_tunnel_model(job_state, table, track, settings, &start_path, &middle_path, &end_path, piece_length, start_position, end_position,
                       center_x, center_y, width, height, offset_in_run, &cutout_path, &flags_copy, list, tunnel_index, run_length, type);
}

}
