#include "nolimits/commands/depump_command.hpp"

#include "engine/allege.hpp"
#include "engine/collada_timer.hpp"
#include "engine/intersection.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/depump_run.hpp"
#include "nolimits/depump_sample_position.hpp"
#include "nolimits/depump_target.hpp"
#include "nolimits/editor_menu.hpp"
#include "nolimits/input_block_scope.hpp"
#include "nolimits/park.hpp"
#include "nolimits/step_point.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_vertex.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace nolimits {
namespace {
struct SimplexPoint {
    double x;
    double y;
    double z;
    double slider;
};

constexpr std::uint32_t VERTEX_CHANGES = 1;

constexpr std::uint64_t PASS_STEP_COUNT = 1;

constexpr std::size_t SIMPLEX_SIZE = 5;

constexpr std::uint32_t maximum_iterations = 0x94;

constexpr double SIMPLEX_SIZE_DIVISOR = 5.0;

constexpr double REDUCTION_FACTOR = 0.5;

constexpr double TOLERANCE_FRACTION = 0.33;

constexpr double SLIDER_NUDGE = 0.31;

constexpr double CONVERGENCE_LIMIT = 0.005;

constexpr double NEGLIGIBLE_LENGTH = 0x1p-22;

StepPoint const& checked_step_point(CustomTrack const& track, std::size_t index) {
    auto const& step_points = track.step_points;
    ASSERT_VECTOR_INDEX(index, step_points.size());
    return step_points[index];
}

std::int32_t wrapped_index(std::int32_t value, std::int32_t period) {
    while (value >= period) {
        value -= period;
    }
    while (value < 0) {
        value += period;
    }
    return value;
}

struct NeighborIndices {
    std::int32_t previous;
    std::int32_t current;
    std::int32_t next;
};

NeighborIndices clamped_neighbors(std::int32_t base, std::int32_t upper) {
    auto const previous_limit = base - 1 < upper ? base - 1 : upper;
    auto const previous = base > 1 ? previous_limit : 0;
    auto const next_candidate = base + 1;
    auto next = next_candidate >= upper ? upper : base + 1;
    auto const current_limit = base < upper ? base : upper;
    auto const current = base > 0 ? current_limit : 0;
    if (base < 0) {
        next = 0;
    }
    return {.previous = previous, .current = current, .next = next};
}

NeighborIndices wrapped_neighbors(std::int32_t base, std::int32_t period) {
    if (period < 2) {
        return {.previous = 0, .current = 0, .next = 0};
    }
    return {.previous = wrapped_index(base - 1, period), .current = wrapped_index(base, period), .next = wrapped_index(base + 1, period)};
}

struct SampleNeighbors {
    std::int32_t previous;
    std::int32_t next;
};

SampleNeighbors clamped_sample_neighbors(std::uint64_t index, std::int32_t upper) {
    auto const previous_candidate = static_cast<std::int32_t>(index - 1);
    auto const previous_limit = previous_candidate < upper ? previous_candidate : upper;
    auto const previous = index > 1 ? previous_limit : 0;
    auto const next_candidate = static_cast<std::int32_t>(index) + 1;
    auto const next = next_candidate >= upper ? upper : static_cast<std::int32_t>(index) + 1;
    return {.previous = previous, .next = next};
}

SampleNeighbors wrapped_sample_neighbors(std::uint64_t index, std::int32_t period) {
    if (period == 1) {
        return {.previous = 0, .next = 0};
    }
    auto const position = static_cast<std::int32_t>(index);
    return {.previous = wrapped_index(period - 1 + position, period), .next = wrapped_index(period + 1 + position, period)};
}
}

DepumpVerticesCommand::DepumpVerticesCommand(Park* owner, std::int32_t coaster, std::int32_t const* parameter)
    : ParkCommand(owner), coaster_index(coaster) {
    set_name("Depump");
    auto coaster_reference = owner->retain_coaster(coaster);
    auto* const reserved_coaster = coaster_reference.get();
    auto const track_count = static_cast<std::int32_t>(reserved_coaster->custom_tracks.size());
    if (track_count > 0) {
        auto const track_limit = static_cast<std::uint64_t>(static_cast<std::uint32_t>(track_count));
        for (std::uint64_t track_position = 0; track_position != track_limit; ++track_position) {
            auto* const track = reserved_coaster->custom_track_at(static_cast<std::int32_t>(track_position));
            auto const vertex_total = static_cast<std::int32_t>(track->vertices.size());
            if (vertex_total < 1) {
                continue;
            }
            auto const last_position = static_cast<std::int64_t>(vertex_total) - 1;
            auto const vertex_limit = static_cast<std::uint64_t>(static_cast<std::uint32_t>(vertex_total));
            auto const closed = track->closed_circuit;
            for (std::uint64_t vertex_position = 0; vertex_position != vertex_limit; ++vertex_position) {
                auto* const vertex = track->vertex(static_cast<std::int32_t>(vertex_position));
                if (!vertex->pick_selected(0)) {
                    continue;
                }
                auto const flags = vertex->modification_flags().flags;
                if ((static_cast<std::uint32_t>(*parameter) & flags) == 0) {
                    continue;
                }
                if (vertex->locked) {
                    continue;
                }
                NLVertex* previous = nullptr;
                NLVertex* next = nullptr;
                auto const has_following = static_cast<std::int64_t>(vertex_position) < last_position;
                if (vertex_position != 0) {
                    previous = track->vertex(static_cast<std::int32_t>(vertex_position - 1));
                } else if (closed) {
                    previous = track->vertex(static_cast<std::int32_t>(last_position));
                }
                if (has_following) {
                    next = track->vertex(static_cast<std::int32_t>(vertex_position + 1));
                } else if (closed) {
                    next = track->vertex(0);
                }
                engine::Vector3<double> tolerance;
                if (previous != nullptr || next != nullptr) {
                    double x_sum = 0;
                    double y_sum = 0;
                    double z_sum = 0;
                    std::int32_t neighbor_count = 1;
                    if (previous != nullptr) {
                        x_sum = std::fabs(previous->position.x - vertex->position.x);
                        y_sum = std::fabs(previous->position.y - vertex->position.y);
                        z_sum = std::fabs(previous->position.z - vertex->position.z);
                        if (next != nullptr) {
                            neighbor_count = 2;
                        }
                    }
                    if (next != nullptr) {
                        x_sum = x_sum + std::fabs(next->position.x - vertex->position.x);
                        y_sum = y_sum + std::fabs(next->position.y - vertex->position.y);
                        z_sum = z_sum + std::fabs(next->position.z - vertex->position.z);
                    }
                    auto const divisor = static_cast<double>(neighbor_count);
                    tolerance.z = z_sum / divisor;
                    tolerance.x = x_sum / divisor;
                    tolerance.y = y_sum / divisor;
                }
                targets.emplace_back(tolerance, static_cast<std::int32_t>(track_position), static_cast<std::int32_t>(vertex_position));
            }
        }
        auto const run_track_count = static_cast<std::int32_t>(reserved_coaster->custom_tracks.size());
        for (std::int32_t track_position = 0; track_position < run_track_count; ++track_position) {
            auto* const track = reserved_coaster->custom_track_at(track_position);
            auto const vertex_total = static_cast<std::int32_t>(track->vertices.size());
            std::int32_t run_start = 0;
            auto const last_vertex = vertex_total - 1;
            if (last_vertex < 0) {
                continue;
            }
            bool in_run = false;
            auto const vertex_limit = static_cast<std::uint64_t>(static_cast<std::uint32_t>(vertex_total));
            for (std::uint64_t vertex_position = 0; vertex_position != vertex_limit; ++vertex_position) {
                auto* const vertex = track->vertex(static_cast<std::int32_t>(vertex_position));
                if (vertex->pick_selected(0)) {
                    auto const flags = vertex->modification_flags().flags;
                    if ((static_cast<std::uint32_t>(*parameter) & flags) != 0 && !vertex->locked) {
                        if (!in_run) {
                            run_start = static_cast<std::int32_t>(vertex_position);
                        }
                        in_run = true;
                        continue;
                    }
                }
                if (!in_run) {
                    continue;
                }
                runs.emplace_back(run_start, static_cast<std::int32_t>(vertex_position - 1), track_position);
                in_run = false;
            }
            if (in_run) {
                runs.emplace_back(run_start, last_vertex, track_position);
            }
        }
    }
    for (auto& run : runs) {
        auto* const track = reserved_coaster->custom_track_at(run.track_index);
        auto const vertex_maximum = static_cast<std::int32_t>(track->vertices.size()) - 1;
        auto const first_lowered = run.first_vertex_index + (-2);
        auto const last_raised = run.last_vertex_index + 2;
        auto const first_limited = first_lowered < vertex_maximum ? first_lowered : vertex_maximum;
        auto const last_limited = last_raised < vertex_maximum ? last_raised : vertex_maximum;
        auto const original_first_vertex_index = run.first_vertex_index;
        auto const original_last_vertex_index = run.last_vertex_index;
        run.first_vertex_index = original_first_vertex_index > 2 ? first_limited : 0;
        run.last_vertex_index = original_last_vertex_index > -2 ? last_limited : 0;
    }
    auto const run_count = runs.size();
    if (run_count >= 2) {
        for (auto position = run_count; position > 1; --position) {
            auto& current = runs[position - 1];
            auto& before = runs[position - 2];
            if (current.track_index != before.track_index) {
                continue;
            }
            if (current.first_vertex_index > before.last_vertex_index) {
                continue;
            }
            before.last_vertex_index = current.last_vertex_index;
            runs.erase(runs.begin() + static_cast<std::ptrdiff_t>(position - 1));
        }
    }
    for (auto& run : runs) {
        auto* const track = reserved_coaster->custom_track_at(run.track_index);
        auto const length = track->trace_length(TrackTrace::heartline);
        auto const closed = track->closed_circuit;
        auto from_distance = 0.0;
        auto to_distance = length;
        auto run_length = length;
        auto const spans_closed_circuit = closed && run.first_vertex_index == 0 &&
                                          run.last_vertex_index == static_cast<std::int32_t>(track->vertices.size()) - 1;
        if (!spans_closed_circuit) {
            auto const first_coord = track->step_coord_from_vertex_span_position(static_cast<double>(run.first_vertex_index));
            auto const last_coord = track->step_coord_from_vertex_span_position(static_cast<double>(run.last_vertex_index));
            from_distance = track->trace_distance(TrackTrace::heartline, first_coord);
            to_distance = track->trace_distance(TrackTrace::heartline, last_coord);
            run_length = track_distance_ahead(closed, closed, length, from_distance, to_distance);
        }
        run.length = run_length;
        auto const segments = segment_count(SegmentRounding::nearest, run_length, 2.4);
        auto const segment_total = segments != 0 ? segments : 1;
        auto const position_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(segment_total) + 1u);
        run.sample_positions.resize(static_cast<std::size_t>(static_cast<std::int64_t>(position_count)));
        if (segment_total < 0) {
            continue;
        }
        auto const sample_limit = static_cast<std::uint64_t>(static_cast<std::uint32_t>(position_count));
        for (std::uint64_t sample_position = 0; sample_position != sample_limit; ++sample_position) {
            auto const distance = segment_boundary_position(static_cast<std::int32_t>(sample_position), segment_total, length, run.length,
                                                            from_distance, to_distance);
            auto const coord = track->step_coord_from_distance(TrackTrace::heartline, distance, nullptr, nullptr);
            engine::Matrix4x3rm<double> frame;
            track->matrix_at(TrackTrace::heartline, coord, true, frame);
            auto& stored = run.sample_positions[sample_position];
            stored.x = frame.rows[0][3];
            stored.y = frame.rows[1][3];
            stored.z = frame.rows[2][3];
        }
    }
}

double DepumpVerticesCommand::measure_pump(NLCoaster* coaster, bool curve_only) {
    double measure = 0.0;
    for (auto& run : runs) {
        auto* const track = coaster->custom_track_at(run.track_index);
        auto const& step_points = track->step_points;
        auto const step_count = step_points.size();
        auto const step_count_low = static_cast<std::int32_t>(step_count);
        auto const closed = track->closed_circuit;
        std::int32_t first_step = 0;
        std::int32_t sample_total = 0;
        bool wrapped = false;
        bool duplicate_end = false;
        auto const compare_boundary = [&](std::int32_t last_step) {
            ASSERT(!step_points.empty());
            auto const last_index = static_cast<std::size_t>(static_cast<std::int64_t>(last_step));
            ASSERT_VECTOR_INDEX(last_index, step_count);
            auto const& first_point = step_points[0];
            auto const& last_point = step_points[last_index];
            if (first_point.position.x == last_point.position.x && first_point.position.y == last_point.position.y) {
                duplicate_end = first_point.position.z == last_point.position.z;
                sample_total -= duplicate_end ? 1 : 0;
            } else {
                duplicate_end = false;
            }
            wrapped = true;
        };
        auto const clamp_to_steps = [&](std::int32_t value) {
            auto const upper = step_count_low - 1;
            auto const limited = value < upper ? value : upper;
            return value > 0 ? limited : 0;
        };
        if (closed && run.first_vertex_index == 0 && run.last_vertex_index == static_cast<std::int32_t>(track->vertices.size()) - 1) {
            first_step = 0;
            sample_total = step_count_low;
            compare_boundary(step_count_low - 1);
        } else {
            auto const first_coord = track->step_coord_from_vertex_span_position(static_cast<double>(run.first_vertex_index));
            auto const first_rounded = first_coord.rounded();
            auto const last_coord = track->step_coord_from_vertex_span_position(static_cast<double>(run.last_vertex_index));
            auto const last_rounded = last_coord.rounded();
            first_step = clamp_to_steps(first_rounded);
            auto const last_step = clamp_to_steps(last_rounded);
            if (closed && last_step - first_step < 0) {
                sample_total = step_count_low - first_step + last_step + 2;
                compare_boundary(last_step);
            } else {
                sample_total = last_step - first_step + 1;
            }
        }
        if (sample_total < 2) {
            continue;
        }
        auto const sample_count = static_cast<std::size_t>(static_cast<std::uint32_t>(sample_total));
        curve_samples.resize(sample_count);
        auto const period = step_count_low - (duplicate_end ? 1 : 0);
        auto const sample_limit = static_cast<std::uint64_t>(static_cast<std::uint32_t>(sample_total));
        for (std::uint64_t sample_position = 0; sample_position != sample_limit; ++sample_position) {
            auto const position = static_cast<std::int32_t>(sample_position);
            NeighborIndices neighbors_at;
            if (!wrapped) {
                neighbors_at = clamped_neighbors(first_step + position, step_count_low - 1);
            } else {
                neighbors_at = wrapped_neighbors(first_step + period + position, period);
            }
            auto const previous_index = static_cast<std::size_t>(static_cast<std::int64_t>(neighbors_at.previous));
            auto const next_index = static_cast<std::size_t>(static_cast<std::int64_t>(neighbors_at.next));
            auto const current_index = static_cast<std::size_t>(static_cast<std::int64_t>(neighbors_at.current));
            auto const& previous_point = checked_step_point(*track, previous_index);
            auto const& next_point = checked_step_point(*track, next_index);
            auto* const samples = curve_samples.data();
            if (!curve_only) {
                auto const& current_point = checked_step_point(*track, current_index);
                auto const& reference = run.sample_positions;
                if (reference.size() >= 2) {
                    double nearest = FLT_MAX;
                    bool found_close = false;
                    for (std::size_t reference_index = 0; reference_index != reference.size() - 1; ++reference_index) {
                        auto const& start = reference[reference_index];
                        auto const& end = reference[reference_index + 1];
                        engine::Vector3<double> const start_point{.x = start.x, .y = start.y, .z = start.z};
                        engine::Vector3<double> const direction{.x = end.x - start.x, .y = end.y - start.y, .z = end.z - start.z};
                        double parameter = 0;
                        auto const squared = engine::squared_distance_to_segment(current_point.position, start_point, direction, parameter);
                        if (squared <= 1.44) {
                            found_close = true;
                            break;
                        }
                        if (squared < nearest) {
                            nearest = squared;
                        }
                    }
                    if (!found_close) {
                        auto const excess = std::sqrt(nearest) + -1.2;
                        if (!(excess <= 0.0)) {
                            auto const penalty_scale = excess * 0.5 + 1.0;
                            measure = initial_measure * penalty_scale + measure;
                        }
                    }
                }
            }
            double span;
            if (next_point.cumulative_arc_length > previous_point.cumulative_arc_length) {
                span = next_point.cumulative_arc_length - previous_point.cumulative_arc_length;
            } else if (!wrapped || !(next_point.cumulative_arc_length < previous_point.cumulative_arc_length)) {
                span = 0.0;
            } else {
                auto const total = track->total_arc_length();
                span = total - previous_point.cumulative_arc_length;
                span = span + next_point.cumulative_arc_length;
            }
            span = span < NEGLIGIBLE_LENGTH ? 0.0 : span;
            auto& sample = samples[sample_position];
            sample.length = span;
            if (span == 0) {
                sample.tangent_x = 0;
                sample.tangent_y = 0;
                sample.tangent_z = 0;
                continue;
            }
            auto const delta_x = next_point.position.x - previous_point.position.x;
            auto const delta_y = next_point.position.y - previous_point.position.y;
            auto const delta_z = next_point.position.z - previous_point.position.z;
            auto const length = std::sqrt(delta_z * delta_z + (delta_x * delta_x + delta_y * delta_y));
            if (length < engine::negligible_magnitude<double>) {
                sample.tangent_x = 0;
                sample.tangent_y = 0;
                sample.tangent_z = 0;
                continue;
            }
            auto const inverse = 1.0 / length;
            sample.tangent_x = delta_x * inverse;
            sample.tangent_y = delta_y * inverse;
            sample.tangent_z = delta_z * inverse;
        }
        auto* const samples = curve_samples.data();
        for (std::uint64_t sample_position = 0; sample_position != sample_limit; ++sample_position) {
            auto& sample = samples[sample_position];
            auto const length = sample.length;
            if (length == 0) {
                sample.curvature_x = 0;
                sample.curvature_y = 0;
                sample.curvature_z = 0;
                continue;
            }
            SampleNeighbors around;
            if (!wrapped) {
                around = clamped_sample_neighbors(sample_position, sample_total - 1);
            } else {
                around = wrapped_sample_neighbors(sample_position, sample_total);
            }
            auto const& previous_sample = samples[around.previous];
            auto const& next_sample = samples[around.next];
            auto const z_change = next_sample.tangent_z - previous_sample.tangent_z;
            auto const x_change = next_sample.tangent_x - previous_sample.tangent_x;
            auto const y_change = next_sample.tangent_y - previous_sample.tangent_y;
            sample.curvature_z = z_change / length;
            sample.curvature_x = x_change / length;
            sample.curvature_y = y_change / length;
        }
        for (std::uint64_t sample_position = 0; sample_position != sample_limit; ++sample_position) {
            auto const& sample = samples[sample_position];
            auto const length = sample.length;
            double change = 0.0;
            if (length != 0) {
                SampleNeighbors around;
                if (!wrapped) {
                    around = clamped_sample_neighbors(sample_position, sample_total - 1);
                } else {
                    around = wrapped_sample_neighbors(sample_position, sample_total);
                }
                auto const& previous_sample = samples[around.previous];
                auto const& next_sample = samples[around.next];
                auto const x_change = (next_sample.curvature_x - previous_sample.curvature_x) / length;
                auto const y_change = (next_sample.curvature_y - previous_sample.curvature_y) / length;
                auto const z_change = (next_sample.curvature_z - previous_sample.curvature_z) / length;
                change = z_change * z_change + (x_change * x_change + y_change * y_change);
            }
            measure = measure + change;
        }
    }
    return measure;
}

void DepumpVerticesCommand::restore_neighbor_vertices(NLCoaster* coaster) {
    if (neighbors.empty()) {
        return;
    }
    for (auto const& neighbor : neighbors) {
        auto* const track = coaster->custom_track_at(neighbor.track_index);
        auto* const vertex = track->vertex(neighbor.vertex_index);
        vertex->store(neighbor.position.x, neighbor.position.y, neighbor.position.z, neighbor.weight);
    }
    coaster->add_changes(VERTEX_CHANGES);
}

void DepumpVerticesCommand::restore_target_vertices(NLCoaster* coaster) {
    if (targets.empty()) {
        restore_neighbor_vertices(coaster);
        return;
    }
    for (auto const& target : targets) {
        auto* const track = coaster->custom_track_at(target.track_index);
        auto* const vertex = track->vertex(target.vertex_index);
        vertex->store(target.position_x, target.position_y, target.position_z, target.weight);
    }
    restore_neighbor_vertices(coaster);
    coaster->add_changes(VERTEX_CHANGES);
}

void DepumpVerticesCommand::capture_vertices(NLCoaster* coaster) {
    for (auto& target : targets) {
        auto* const track = coaster->custom_track_at(target.track_index);
        auto* const vertex = track->vertex(target.vertex_index);
        target.position_x = vertex->position.x;
        target.position_y = vertex->position.y;
        target.position_z = vertex->position.z;
        target.weight = vertex->weight;
    }
    neighbors.clear();
    auto const track_count = static_cast<std::int32_t>(coaster->custom_tracks.size());
    if (track_count < 1) {
        return;
    }
    auto const track_limit = static_cast<std::uint64_t>(static_cast<std::uint32_t>(track_count));
    for (std::uint64_t track_position = 0; track_position != track_limit; ++track_position) {
        auto* const track = coaster->custom_track_at(static_cast<std::int32_t>(track_position));
        auto const vertex_total = static_cast<std::int32_t>(track->vertices.size());
        if (vertex_total < 1) {
            continue;
        }
        auto const last_position = static_cast<std::uint64_t>(static_cast<std::uint32_t>(vertex_total - 1));
        auto const second_last_position = static_cast<std::uint64_t>(static_cast<std::uint32_t>(vertex_total - 2));
        auto const vertex_limit = static_cast<std::uint64_t>(static_cast<std::uint32_t>(vertex_total));
        for (std::uint64_t vertex_position = 0; vertex_position != vertex_limit; ++vertex_position) {
            auto* const vertex = track->vertex(static_cast<std::int32_t>(vertex_position));
            if (vertex->strict == 0) {
                if (track->closed_circuit) {
                    continue;
                }
                if (vertex_position >= 2 && vertex_position != last_position && vertex_position != second_last_position) {
                    continue;
                }
            }
            auto const found = std::find_if(targets.begin(), targets.end(), [&](DepumpTarget const& target) {
                return track_position == static_cast<std::uint32_t>(target.track_index) &&
                       vertex_position == static_cast<std::uint32_t>(target.vertex_index);
            });
            if (found != targets.end()) {
                continue;
            }
            neighbors.push_back({.position = vertex->position,
                                 .weight = vertex->weight,
                                 .track_index = static_cast<std::int32_t>(track_position),
                                 .vertex_index = static_cast<std::int32_t>(vertex_position)});
        }
    }
}

bool DepumpVerticesCommand::optimize_vertices(engine::JobState* job_state, NLCoaster* coaster, double* measure) {
    auto const vertex_total = targets.size();
    auto step = job_state->begin_progress_step(
        static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(7 * vertex_total))));
    auto const cancelled_exit = [&] {
        restore_target_vertices(coaster);
        coaster->add_changes(VERTEX_CHANGES);
        coaster->rebuild(nullptr);
        *measure = initial_measure;
        return false;
    };
    auto const completed_exit = [&] {
        restore_neighbor_vertices(coaster);
        coaster->add_changes(VERTEX_CHANGES);
        coaster->rebuild(nullptr);
        return true;
    };
    auto const target_count = static_cast<std::int32_t>(vertex_total);
    if (target_count < 1) {
        return completed_exit();
    }
    auto const target_limit = static_cast<std::uint64_t>(static_cast<std::uint32_t>(vertex_total));
    auto const signed_total = static_cast<std::int64_t>(target_count);
    std::uint64_t pass = 0;
    for (;;) {
        auto const pass_start = *measure;
        auto const ratio = static_cast<double>(static_cast<std::int32_t>(pass + 1)) / 7.0;
        auto const root = std::fabs(std::sqrt(ratio));
        auto const scale = ratio == (-std::numeric_limits<double>::infinity()) ? std::numeric_limits<double>::infinity() : root;
        for (std::uint64_t position = 0; position != target_limit; ++position) {
            auto const target_index =
                (pass & 1) == 0 ? static_cast<std::int32_t>(position)
                                : static_cast<std::int32_t>(static_cast<std::uint32_t>(vertex_total) + ~static_cast<std::uint32_t>(position));
            auto& target = targets.data()[target_index];
            auto* const track = coaster->custom_track_at(target.track_index);
            auto* const vertex = track->vertex(target.vertex_index);
            auto const original_x = vertex->position.x;
            auto const original_y = vertex->position.y;
            auto const original_z = vertex->position.z;
            auto const original_weight = vertex->weight;
            std::array<SimplexPoint, SIMPLEX_SIZE> points;
            std::array<double, SIMPLEX_SIZE> values;
            std::array<std::uint8_t, SIMPLEX_SIZE> evaluated;
            evaluated[0] = 1;
            values[0] = *measure;
            points[0] = {.x = original_x, .y = original_y, .z = original_z, .slider = vertex_weight_slider_value(original_weight)};
            std::uint32_t iteration = 0;
            points[1] = points[0];
            points[1].x = target.tolerance.x * TOLERANCE_FRACTION + points[1].x;
            points[2] = points[0];
            points[2].y = target.tolerance.y * TOLERANCE_FRACTION + points[2].y;
            points[3] = points[0];
            evaluated[1] = 0;
            evaluated[2] = 0;
            evaluated[3] = 0;
            points[3].z = target.tolerance.z * TOLERANCE_FRACTION + points[3].z;
            evaluated[4] = 0;
            points[4] = points[0];
            auto const slider_direction = points[4].slider < 0.5 ? SLIDER_NUDGE : -SLIDER_NUDGE;
            points[4].slider = points[4].slider + slider_direction;
            auto const progress = position + pass * static_cast<std::uint64_t>(signed_total);
            auto const apply_point = [&](SimplexPoint const& point) {
                auto const weight = vertex_weight_from_slider_value(point.slider);
                vertex->store(point.x, point.y, point.z, weight);
            };
            auto const refresh = [&] {
                restore_neighbor_vertices(coaster);
                coaster->add_changes(VERTEX_CHANGES);
                coaster->rebuild(nullptr);
            };
            auto const evaluate_open_points = [&] {
                bool more_points = true;
                for (std::size_t point_index = 0; point_index != SIMPLEX_SIZE; ++point_index) {
                    if (evaluated[point_index] == 0) {
                        apply_point(points[point_index]);
                        refresh();
                        if (job_state->is_cancel_requested()) {
                            return more_points;
                        }
                        step.update(progress, nullptr);
                        if (job_state->is_cancel_requested()) {
                            return more_points;
                        }
                        values[point_index] = measure_pump(coaster, false);
                        evaluated[point_index] = 1;
                    }
                    more_points = point_index < SIMPLEX_SIZE - 1;
                }
                return false;
            };
            auto const evaluate_remaining_points = [&] {
                bool more_points = true;
                for (std::size_t point_index = 0; point_index != SIMPLEX_SIZE; ++point_index) {
                    if (evaluated[point_index] == 0) {
                        apply_point(points[point_index]);
                        refresh();
                        step.update(progress, nullptr);
                        if (job_state->is_cancel_requested()) {
                            return more_points;
                        }
                        values[point_index] = measure_pump(coaster, false);
                    }
                    more_points = point_index < SIMPLEX_SIZE - 1;
                }
                return false;
            };
            if (evaluate_open_points()) {
                return cancelled_exit();
            }
            for (;;) {
                auto lowest = values[1] < values[0] ? values[1] : values[0];
                std::size_t lowest_index = values[1] < values[0] ? 1 : 0;
                auto highest = values[1] > values[0] ? values[1] : values[0];
                std::size_t highest_index = values[1] > values[0] ? 1 : 0;
                for (std::size_t point_index = 2; point_index != SIMPLEX_SIZE; ++point_index) {
                    if (values[point_index] < lowest) {
                        lowest = values[point_index];
                        lowest_index = point_index;
                    }
                    if (values[point_index] > highest) {
                        highest = values[point_index];
                        highest_index = point_index;
                    }
                }
                auto const best_value = lowest;
                auto const worst = points[highest_index];
                auto const centroid_slider =
                    ((((points[0].slider + points[1].slider) + points[2].slider) + points[3].slider) + points[4].slider) / SIMPLEX_SIZE_DIVISOR;
                auto const reflected_slider_offset = centroid_slider - worst.slider;
                auto const reflected_slider = centroid_slider + reflected_slider_offset;
                auto const reflected_weight = vertex_weight_from_slider_value(reflected_slider);
                auto const centroid_x = ((((points[0].x + points[1].x) + points[2].x) + points[3].x) + points[4].x) / SIMPLEX_SIZE_DIVISOR;
                auto const centroid_y = ((((points[0].y + points[1].y) + points[2].y) + points[3].y) + points[4].y) / SIMPLEX_SIZE_DIVISOR;
                auto const centroid_z = ((((points[0].z + points[1].z) + points[2].z) + points[3].z) + points[4].z) / SIMPLEX_SIZE_DIVISOR;
                auto const reflected_x_offset = centroid_x - worst.x;
                auto const reflected_y_offset = centroid_y - worst.y;
                auto const reflected_z_offset = centroid_z - worst.z;
                auto const reflected_x = centroid_x + reflected_x_offset;
                auto const reflected_y = centroid_y + reflected_y_offset;
                auto const reflected_z = centroid_z + reflected_z_offset;
                vertex->store(reflected_x, reflected_y, reflected_z, reflected_weight);
                refresh();
                step.update(progress, nullptr);
                if (job_state->is_cancel_requested()) {
                    return cancelled_exit();
                }
                auto const reflected_value = measure_pump(coaster, false);
                bool finished = false;
                if (reflected_value > values[highest_index]) {
                    auto const best = points[lowest_index];
                    for (std::size_t point_index = 0; point_index != SIMPLEX_SIZE; ++point_index) {
                        if (point_index == lowest_index) {
                            continue;
                        }
                        auto& point = points[point_index];
                        auto const x_offset = point.x - best.x;
                        auto const y_offset = point.y - best.y;
                        auto const z_offset = point.z - best.z;
                        auto const slider_offset = point.slider - best.slider;
                        auto const x_scaled = x_offset * REDUCTION_FACTOR;
                        auto const y_scaled = y_offset * REDUCTION_FACTOR;
                        auto const z_scaled = z_offset * REDUCTION_FACTOR;
                        auto const slider_scaled = slider_offset * REDUCTION_FACTOR;
                        point.x = best.x + x_scaled;
                        point.y = best.y + y_scaled;
                        point.z = best.z + z_scaled;
                        point.slider = best.slider + slider_scaled;
                        evaluated[point_index] = 0;
                    }
                    bool converged = true;
                    for (std::size_t point_index = 0; point_index != SIMPLEX_SIZE; ++point_index) {
                        if (point_index == lowest_index) {
                            continue;
                        }
                        auto const& point = points[point_index];
                        if (std::fabs(best.x - point.x) > CONVERGENCE_LIMIT || std::fabs(best.y - point.y) > CONVERGENCE_LIMIT ||
                            std::fabs(best.z - point.z) > CONVERGENCE_LIMIT || std::fabs(best.slider - point.slider) > CONVERGENCE_LIMIT) {
                            converged = false;
                            break;
                        }
                    }
                    finished = converged || iteration > maximum_iterations;
                } else if (!(reflected_value < best_value)) {
                    points[highest_index] = {.x = reflected_x, .y = reflected_y, .z = reflected_z, .slider = reflected_slider};
                    values[highest_index] = reflected_value;
                    evaluated[highest_index] = 1;
                    finished = iteration > maximum_iterations;
                } else {
                    auto const x_doubled = reflected_x_offset + reflected_x_offset;
                    auto const y_doubled = reflected_y_offset + reflected_y_offset;
                    auto const z_doubled = reflected_z_offset + reflected_z_offset;
                    auto const slider_doubled = reflected_slider_offset + reflected_slider_offset;
                    points[highest_index] = {.x = centroid_x + x_doubled,
                                             .y = centroid_y + y_doubled,
                                             .z = centroid_z + z_doubled,
                                             .slider = centroid_slider + slider_doubled};
                    evaluated[highest_index] = 0;
                    finished = iteration > maximum_iterations;
                }
                if (finished) {
                    break;
                }
                ++iteration;
                if (evaluate_open_points()) {
                    return cancelled_exit();
                }
            }
            if (evaluate_remaining_points()) {
                return cancelled_exit();
            }
            auto lowest = values[1] < values[0] ? values[1] : values[0];
            std::size_t lowest_index = values[1] < values[0] ? 1 : 0;
            for (std::size_t point_index = 2; point_index != SIMPLEX_SIZE; ++point_index) {
                if (values[point_index] < lowest) {
                    lowest = values[point_index];
                    lowest_index = point_index;
                }
            }
            if (!(lowest < *measure)) {
                vertex->store(original_x, original_y, original_z, original_weight);
                continue;
            }
            auto const best = points[lowest_index];
            auto const original_slider = vertex_weight_slider_value(original_weight);
            auto const slider_difference = best.slider - original_slider;
            auto const blended_weight = vertex_weight_from_slider_value(scale * slider_difference + original_slider);
            vertex->position.x = original_x + (best.x - original_x) * scale;
            vertex->position.y = original_y + (best.y - original_y) * scale;
            vertex->position.z = scale * (best.z - original_z) + original_z;
            vertex->weight = blended_weight;
            restore_neighbor_vertices(coaster);
            coaster->add_changes(VERTEX_CHANGES);
            coaster->rebuild(nullptr);
            auto const blended_value = measure_pump(coaster, false);
            if (blended_value > *measure) {
                auto const best_weight = vertex_weight_from_slider_value(best.slider);
                vertex->store(best.x, best.y, best.z, best_weight);
                *measure = lowest;
            } else {
                *measure = blended_value;
            }
        }
        if (!(*measure != pass_start && pass < 6)) {
            break;
        }
        ++pass;
    }
    return completed_exit();
}

void DepumpVerticesCommand::undo(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    restore_target_vertices(coaster_reference.get());
}

bool DepumpVerticesCommand::execute(engine::JobState* job_state) {
    InputBlockScope input_block;
    engine::ColladaTimer timer("Depumping", 1, engine::LogLevel::notice);
    engine::ColladaTimer::start(&timer);
    engine::set_job_status(*job_state, "Depumping", engine::JobStatusStyle::cancellable);
    auto step = job_state->begin_progress_step(PASS_STEP_COUNT);
    step.set(PASS_STEP_COUNT, "Depumping Vertices");
    auto coaster_reference = park->retain_coaster(coaster_index);
    capture_vertices(coaster_reference.get());
    auto const previous_state = park->exchange_state_flag(false);
    auto* const coaster = coaster_reference.get();
    auto const previous_update_only = coaster->step_point_pos_and_length_update_only;
    coaster->step_point_pos_and_length_update_only = true;
    auto measure = measure_pump(coaster, true);
    initial_measure = measure;
    bool result = false;
    if (measure >= engine::negligible_magnitude<double>) {
        result = optimize_vertices(job_state, coaster, &measure);
    }
    coaster->step_point_pos_and_length_update_only = previous_update_only;
    coaster->add_changes(VERTEX_CHANGES);
    coaster_reference.reset();
    park->exchange_state_flag(previous_state);
    engine::ColladaTimer::finish(&timer, nullptr);
    std::vector<DepumpCurveSample>().swap(curve_samples);
    park->update_changes(nullptr);
    job_state->close_progress();
    return result;
}
}
