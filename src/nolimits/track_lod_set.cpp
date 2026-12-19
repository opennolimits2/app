#include "nolimits/track_lod_set.hpp"

#include "engine/scalar_math.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/final_render.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_module_element.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_profile_sweep.hpp"
#include "nolimits/track_segment_build_context.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <utility>

namespace nolimits {
namespace {
constexpr auto MINIMUM_SWEEP_LENGTH = 0x1p-22;

std::int32_t rounded(double value) {
    auto const offset = !(value >= 0.0) ? -0x1.ffffffffffffcp-2 : 0.5;
    return static_cast<std::int32_t>(value + offset);
}

std::uint32_t halved_detail(std::uint32_t count) {
    auto const halved = count >> 1;
    return halved > 3 ? halved : 3;
}

std::int32_t limited_repeats(std::int32_t count, std::int32_t limit) {
    auto const limited = count < limit ? count : limit;
    return count > 1 ? limited : 1;
}
}

void TrackLodSet::add_tube_lods(void* first_source, void* second_source, Track const* track, TrackSegmentBuildContext const* context,
                                TubeFlag* flags, double length, double start_position, double end_position, float radius, float width,
                                float third_scale, double fourth_scale, double fifth_scale) {
    auto const sweep = track->profile_sweep(context, start_position, end_position, length, static_cast<double>(width));
    auto const sweep_length = sweep.length;
    if (sweep_length < MINIMUM_SWEEP_LENGTH) {
        return;
    }
    auto const ratio = radius / 0.06985f;
    auto const scaled = std::fabs(std::sqrt(ratio)) * 12.0f;
    auto const detail_scale = ratio == -std::numeric_limits<float>::infinity() ? std::numeric_limits<float>::infinity() : scaled;
    auto const detail_adjustment = !(detail_scale >= 0.0f) ? -0.49999988f : 0.5f;
    auto detail = static_cast<std::int32_t>(detail_scale + detail_adjustment);
    detail = detail < 0x40 ? detail : 0x40;
    detail = detail > 3 ? detail : 3;
    auto const first_segments = static_cast<std::uint32_t>(detail) + (detail > 3 ? static_cast<std::uint32_t>(detail) & 1 : 0);
    auto const second_segments = halved_detail(first_segments);
    auto const third_segments = halved_detail(second_segments);
    auto const fourth_segments = halved_detail(third_segments);
    auto const piece_length = engine::propagating_maximum(fifth_scale, 0.28);
    auto tube_flags = *flags;
    auto const has_offset_ramp = has_flag(tube_flags, TubeFlag::offset_ramp_at_start | TubeFlag::offset_ramp_at_end);
    auto const length_steps = static_cast<std::int32_t>(std::ceil(sweep_length / piece_length));
    auto const point_count = context->point_count;
    auto const point_count_double = static_cast<double>(point_count);
    auto const first_limit =static_cast<std::int32_t>(point_count_double / 1.8);
    auto const base_steps = has_offset_ramp ? length_steps : 1;
    auto const turns = sweep_length / (static_cast<double>(radius) * 0x1.921fb54442d18p4);
    auto const rounded_turns = rounded(turns);
    auto const ring_step = static_cast<std::uint32_t>(rounded_turns > 1 ? rounded_turns : 1);
    auto widest = std::max(base_steps, first_limit);
    widest = std::max(widest, rounded_turns);
    widest = std::max(widest, 1);
    auto const ring_groups = (static_cast<std::uint32_t>(widest) - 1) / ring_step + 1;
    auto const second_total = static_cast<std::int32_t>(ring_step * ring_groups);
    auto const doubled_length = static_cast<std::int32_t>(std::ceil(sweep_length + sweep_length));
    auto const point_floor = std::max(point_count, doubled_length);
    auto const below_floor = second_total < point_floor ? 1 : 0;
    auto const surplus = std::max(point_floor, second_total) - (second_total + below_floor);
    auto const quarter_points = static_cast<std::int32_t>(point_count_double * 0.25);
    auto const extra_groups = static_cast<std::uint32_t>(surplus) / ring_step + below_floor;
    auto const third_total = std::max(base_steps, quarter_points);
    auto const sixth_points = static_cast<std::int32_t>(point_count_double / 6.2);
    auto const total_groups = ring_groups + extra_groups;
    auto const fourth_total = std::max(base_steps, sixth_points);
    if (context->open_start) {
        tube_flags |= TubeFlag::start_cap;
        *flags = tube_flags;
    }
    auto const first_total = static_cast<std::int32_t>(ring_step * total_groups);
    if (context->open_end) {
        tube_flags |= TubeFlag::end_cap;
        *flags = tube_flags;
    }
    auto const& settings = context->settings();
    auto const* mode_source = &settings.main_color;
    if (has_flag(tube_flags, TubeFlag::mirrored_rail | TubeFlag::rail | TubeFlag::x_rail)) {
        mode_source = &settings.rail_color;
    } else if (has_flag(tube_flags, TubeFlag::mirrored_four_dimensional_rail | TubeFlag::four_dimensional_rail)) {
        mode_source = &settings.tie_color;
    }
    if (first_total == 0) {
        return;
    }
    auto const mode = static_cast<std::uint32_t>(*mode_source);
    auto const wear_type = settings.wear_type;
    auto const rail_type = settings.rail_type;
    auto const wraps = movable_branch;
    auto const build = [&](std::int32_t segments, std::int32_t total, std::int32_t divisor, TubeFlag* level_flags, std::int32_t repeats,
                           std::int32_t level) {
        return build_track_lod_mesh(first_source, second_source, track, wraps, segments, total, divisor, mode, sweep_length, sweep.start_position,
                                    sweep.end_position, sweep.first_offset, sweep.second_offset, radius, width, third_scale, wear_type,
                                    rail_type, level_flags, fourth_scale, repeats, level);
    };
    auto const repeats_for = [&](std::int32_t total) {
        return rounded(sweep_length / static_cast<double>(total) / piece_length);
    };
    auto const ring_divisor = [&](std::int32_t total) {
        return static_cast<std::int32_t>(static_cast<std::uint32_t>(total) / ring_step);
    };
    auto const place_levels = [&] {
        auto highest_level_flags = tube_flags | TubeFlag::textured_with_height_map;
        auto const first_repeats = static_cast<std::int32_t>(sweep_length / static_cast<double>(first_total) / piece_length);
        place(0, build(static_cast<std::int32_t>(first_segments), first_total, ring_divisor(first_total), &highest_level_flags,
                       limited_repeats(first_repeats, static_cast<std::int32_t>(static_cast<std::uint32_t>(first_total) >> 1)), 0));
        if (second_segments == first_segments && second_total == first_total) {
            return;
        }
        auto high_level_flags = *flags | TubeFlag::secondary_mesh | TubeFlag::textured;
        place(1, build(static_cast<std::int32_t>(second_segments), second_total, ring_divisor(second_total), &high_level_flags,
                       limited_repeats(repeats_for(second_total), static_cast<std::int32_t>(static_cast<std::uint32_t>(second_total) >> 1)), 1));
        if (third_segments == second_segments && third_total == second_total) {
            return;
        }
        auto medium_level_flags = *flags;
        place(2, build(static_cast<std::int32_t>(third_segments), third_total, third_total, &medium_level_flags,
                       limited_repeats(repeats_for(third_total), third_total / 2), 2));
        if (fourth_segments == third_segments && fourth_total == third_total) {
            return;
        }
        auto low_level_flags = *flags;
        place(3, build(static_cast<std::int32_t>(fourth_segments), fourth_total, fourth_total, &low_level_flags,
                       limited_repeats(repeats_for(fourth_total), fourth_total / 2), 3));
    };
    place_levels();
    if (slot_count <= 7) {
        ++slot_count;
    }
}

void TrackLodSet::add_profile_lods(void* first_source, void* second_source, Track const* track, TrackSegmentBuildContext const* context,
                                   bool mirrored, WoodenProfileKind kind, double length, double start_position, double end_position) {
    auto const base_width = kind == WoodenProfileKind::timberliner ? 0x1.215b56a4p-1 : 0.5588f;
    auto const width = mirrored ? -base_width : base_width;
    auto const sweep = track->profile_sweep(context, start_position, end_position, length, width);
    auto const sweep_length = sweep.length;
    if (sweep_length < MINIMUM_SWEEP_LENGTH) {
        return;
    }
    auto const piece_length = kind == WoodenProfileKind::rmc ? 1.55624 : 1.1248f;
    auto const doubled_length = static_cast<std::int32_t>(std::ceil(sweep_length + sweep_length));
    auto const point_count = context->point_count;
    auto const point_floor = std::max(point_count, doubled_length);
    auto const point_count_double = static_cast<double>(point_count);
    std::array<std::int32_t, 4> counts;
    counts[3] = point_floor;
    counts[2] = std::max(static_cast<std::int32_t>(point_count_double / 1.5), 1);
    counts[1] = std::max(static_cast<std::int32_t>(point_count_double / 3.0), 1);
    counts[0] = std::max(static_cast<std::int32_t>(point_count_double / 4.5), 1);
    std::array<std::int32_t, 4> outputs;
    align_level_of_detail_counts(&counts[3], &counts[2], &counts[1], &counts[0], &outputs[0], &outputs[1], &outputs[2], &outputs[3], sweep_length,
                                 piece_length);
    auto const edge_flags = static_cast<std::uint32_t>(context->open_start) << 3;
    auto const surface_flags = !context->open_end ? edge_flags : (edge_flags | 0x10);
    auto const mode = static_cast<std::uint32_t>(context->settings().rail_color);
    auto const same_outer_counts = counts[2] == counts[3];
    auto const option = context->settings().wear_type;
    auto const wraps = movable_branch;
    auto const build = [&](std::int32_t count, std::int32_t output, std::uint32_t* level_flags, std::int32_t level) {
        return build_track_lod_mesh_variant(first_source, second_source, track, wraps, count, output, mode, option, sweep_length, sweep.start_position,
                                            sweep.end_position, sweep.first_offset, sweep.second_offset, level_flags, mirrored, kind, level);
    };
    auto const place_levels = [&] {
        auto highest_level_flags = (same_outer_counts ? 3u : 2u) | surface_flags;
        place(0, build(counts[3], outputs[0], &highest_level_flags, 0));
        if (counts[2] == counts[3]) {
            return;
        }
        auto high_level_flags = (same_outer_counts ? 2u : 3u) | surface_flags;
        place(1, build(counts[2], outputs[1], &high_level_flags, 1));
        if (counts[1] == counts[2]) {
            return;
        }
        auto medium_level_flags = surface_flags | 2;
        place(2, build(counts[1], outputs[2], &medium_level_flags, 2));
        if (counts[0] == counts[1]) {
            return;
        }
        auto low_level_flags = surface_flags | 2;
        place(3, build(counts[0], outputs[3], &low_level_flags, 3));
    };
    place_levels();
    if (slot_count <= 7) {
        ++slot_count;
    }
}

void TrackLodSet::add_stepped_lods(void* first_source, void* second_source, Track const* track, TrackSegmentBuildContext const* context,
                                   double length, double start_position, double end_position) {
    auto const sweep = track->profile_sweep(context, start_position, end_position, length, 0.0);
    auto const sweep_length = sweep.length;
    if (sweep_length < MINIMUM_SWEEP_LENGTH) {
        return;
    }
    auto const point_count = context->point_count;
    auto const point_count_double = static_cast<double>(point_count);
    auto const first_points = static_cast<std::uint32_t>(std::max(static_cast<std::int32_t>(point_count_double / 4.5), 1));
    auto const step = static_cast<std::uint32_t>(std::max(rounded(sweep_length / 1.5), 1));
    auto const first_groups = (first_points - 1) / step + 1;
    auto const first_total = step * first_groups;
    auto const third_points = static_cast<std::uint32_t>(std::max(static_cast<std::int32_t>(point_count_double / 3.0), 1));
    auto const third_above = third_points > first_total ? 1u : 0u;
    auto const third_surplus = third_points > first_total ? third_points - first_total - 1 : 0u;
    auto const third_groups = third_surplus / step;
    auto const second_groups = first_groups + (third_groups + third_above);
    auto const second_total = step * second_groups;
    auto const wide_points = static_cast<std::uint32_t>(std::max(static_cast<std::int32_t>(point_count_double / 1.5), 1));
    auto const wide_above = wide_points > second_total ? 1u : 0u;
    auto const wide_surplus = wide_points > second_total ? wide_points - second_total - 1 : 0u;
    auto const doubled_length = static_cast<std::int32_t>(std::ceil(sweep_length + sweep_length));
    auto const point_floor = std::max(point_count, doubled_length);
    auto const wide_groups = wide_surplus / step;
    auto const third_groups_total = first_groups + (wide_above + third_above + wide_groups + third_groups);
    auto const third_total_points = step * third_groups_total;
    auto const below_floor = static_cast<std::int32_t>(third_total_points) < point_floor ? 1u : 0u;
    auto const floor_surplus = static_cast<std::uint32_t>(std::max(point_floor, static_cast<std::int32_t>(third_total_points))) -
                               (third_total_points + below_floor);
    auto const fourth_groups = third_groups_total + (floor_surplus / step + below_floor);
    auto const fourth_total = step * fourth_groups;
    auto const edge_flags = static_cast<std::uint32_t>(context->open_start) << 3;
    auto const surface_flags = !context->open_end ? edge_flags : (edge_flags | 0x10);
    auto const mode = static_cast<std::uint32_t>(context->settings().rail_color);
    auto const same_outer_totals = third_total_points == fourth_total;
    auto const option = context->settings().wear_type;
    auto const wraps = movable_branch;
    auto const build = [&](std::uint32_t total, std::uint32_t* level_flags, std::int32_t level) {
        return build_track_lod_mesh_scaled(first_source, second_source, track, wraps, static_cast<std::int32_t>(total),
                                           static_cast<std::int32_t>(total / step), mode, option, sweep_length, sweep.start_position, sweep.end_position,
                                           sweep.first_offset, sweep.second_offset, 0.3, 0.45, 0.02, level_flags, level);
    };
    auto const place_levels = [&] {
        auto highest_level_flags = (same_outer_totals ? 3u : 2u) | surface_flags;
        place(0, build(fourth_total, &highest_level_flags, 0));
        if (third_total_points == fourth_total) {
            return;
        }
        auto high_level_flags = (same_outer_totals ? 2u : 3u) | surface_flags;
        place(1, build(third_total_points, &high_level_flags, 1));
        if (second_total == third_total_points) {
            return;
        }
        auto medium_level_flags = surface_flags | 2;
        place(2, build(second_total, &medium_level_flags, 2));
        if (first_total == second_total) {
            return;
        }
        auto low_level_flags = surface_flags | 2;
        place(3, build(first_total, &low_level_flags, 3));
    };
    place_levels();
    if (slot_count <= 7) {
        ++slot_count;
    }
}

namespace {
constexpr double BOX_SPINE_STEP_FLOOR = 0.3;
}

void TrackLodSet::add_beam_box_spine_lods(void* first_source, void* second_source, Track const* track,
                                          TrackSegmentBuildContext const* context, BoxSpineSettings const* settings, BeamSpineShape shape,
                                          double length, double start_position, double end_position, double edge_trim, double width,
                                          double height, double wall_thickness, double lateral_offset, double vertical_offset) {
    auto const step = length * 1.5 / static_cast<double>(context->point_count);
    auto const piece_length = step > BOX_SPINE_STEP_FLOOR ? std::fmin(step, 1.3) : BOX_SPINE_STEP_FLOOR;
    if (edge_trim > 0.0) {
        length -= edge_trim + edge_trim;
        auto const first_track_length = track->trace_length(TrackTrace::center);
        start_position = advance_track_position(track->is_closed_circuit(), false, first_track_length, start_position, edge_trim);
        auto const second_track_length = track->trace_length(TrackTrace::center);
        end_position = advance_track_position(track->is_closed_circuit(), false, second_track_length, end_position, -edge_trim);
    }
    if (!(length >= 0.001)) {
        return;
    }
    auto settings_copy = *settings;
    static_cast<FinalRenderSegment*>(shared.get())->add_beam_box_spines(first_source, second_source, track, context, &settings_copy, shape, length,
                                                                         start_position, end_position, piece_length, width, height, wall_thickness,
                                                                         lateral_offset, vertical_offset);
}

engine::RefObject* TrackLodSet::shared_object() const {
    return shared.get();
}

void TrackLodSet::place(std::size_t level, std::unique_ptr<TrackLodMesh> mesh) {
    if (mesh == nullptr) {
        return;
    }
    auto const index = static_cast<std::uint32_t>(slot_count);
    if (index > 7 || slots[index][level] != nullptr) {
        return;
    }
    slots[index][level] = std::move(mesh);
}

void TrackLodSet::merge_duplicate_slots() {
    bool merged;
    do {
        merged = false;
        for (std::size_t first = 0; first != track_lod_slot_count - 1 && !merged; ++first) {
            for (std::size_t second = first + 1; second != track_lod_slot_count && !merged; ++second) {
                auto& first_row = slots[first];
                auto& second_row = slots[second];
                if (first_row[0] == nullptr || second_row[0] == nullptr) {
                    continue;
                }
                bool equivalent = true;
                for (std::size_t level = 1; level != track_lod_level_count && equivalent; ++level) {
                    auto* const first_mesh = first_row[level].get();
                    auto* const second_mesh = second_row[level].get();
                    if ((first_mesh != nullptr) != (second_mesh != nullptr)) {
                        equivalent = false;
                    } else if (first_mesh != nullptr && !first_mesh->can_merge(second_mesh)) {
                        equivalent = false;
                    }
                }
                if (!equivalent) {
                    continue;
                }
                for (std::size_t level = 0; level != track_lod_level_count; ++level) {
                    auto* const first_mesh = first_row[level].get();
                    if (first_mesh == nullptr) {
                        continue;
                    }
                    if (second_row[level] == nullptr) {
                        continue;
                    }
                    first_mesh->merge(second_row[level].get());
                    second_row[level].reset();
                }
                merged = true;
            }
        }
    } while (merged);
}

void TrackLodSet::create_module_elements(engine::JobState* job_state, PathTable* table) {
    auto* const segment = static_cast<FinalRenderSegment*>(shared.get());
    for (std::size_t row = 0; row != track_lod_slot_count; ++row) {
        bool created = false;
        for (std::size_t level = 0; level != track_lod_level_count; ++level) {
            auto* const mesh = slots[row][level].get();
            if (mesh == nullptr) {
                continue;
            }
            auto element = std::make_unique<FinalRenderModuleElement>();
            element->attach_lod_mesh(job_state, mesh, table, !has_flag(segment->flags, engine::GameObjectFlag::moving_object));
            auto const target_slot = static_cast<std::uint32_t>(segment->slot_count);
            if (target_slot <= 7 && segment->slots[target_slot][level] == nullptr) {
                segment->slots[target_slot][level] = std::move(element);
            }
            created = true;
        }
        if (created && segment->slot_count <= 7) {
            ++segment->slot_count;
        }
    }
}

TrackLodSet::TrackLodSet(bool for_movable_branch) {
    movable_branch = for_movable_branch;
    shared.reset(new FinalRenderSegment(for_movable_branch));
}

TrackLodSet::~TrackLodSet() {
    for (auto& slot : slots) {
        for (auto& mesh : slot) {
            mesh.reset();
        }
    }
}
}
