#include "nolimits/custom_track.hpp"

#include "engine/allege.hpp"
#include "engine/entity.hpp"
#include "engine/game_object.hpp"
#include "engine/moving_object.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "engine/vector.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/branch_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/first_vertex_index_less.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/section.hpp"
#include "nolimits/section_separator_point.hpp"
#include "nolimits/segment_section_part.hpp"
#include "nolimits/segment_separator_point.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/step_point.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_pick_object.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_tools.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_vertex.hpp"
#include "nolimits/vertex_span_position_less.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
bool CustomTrack::has_free_strict_vertex() const {
    auto const count = static_cast<std::int32_t>(vertices.size());
    if (closed_circuit) {
        std::uint32_t strict_count = 0;
        if (count >= 1) {
            for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
                strict_count += static_cast<std::uint8_t>(vertices[index]->strict);
            }
        }
        return strict_count != 0 && count - static_cast<std::int32_t>(strict_count) > 2;
    }
    if (count < 1) {
        return false;
    }
    auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(count));
    auto const size = static_cast<std::uint64_t>(vertices.size());
    for (std::uint64_t index = 0; index != total; ++index) {
        if (!vertices[index]->strict || index == 0 || size - 1 == index) {
            continue;
        }
        if (index == 1 && previous_special_track != nullptr) {
            continue;
        }
        if (next_special_track == nullptr || size - 2 != index) {
            return true;
        }
    }
    return false;
}

bool CustomTrack::is_free_vertex(std::int32_t index) const {
    if (closed_circuit) {
        return true;
    }
    if (index == 0) {
        return false;
    }
    auto const position = static_cast<std::int64_t>(index);
    auto const size = static_cast<std::int64_t>(vertices.size());
    if (size - 1 == position) {
        return false;
    }
    if (index == 1 && previous_special_track != nullptr) {
        return false;
    }
    if (next_special_track == nullptr) {
        return true;
    }
    return size - 2 != position;
}

std::int32_t CustomTrack::wrapped_vertex_index(std::int32_t offset) const {
    auto const count = static_cast<std::int32_t>(vertices.size());
    if (count != 0 && closed_circuit) {
        auto reduced = static_cast<std::int32_t>(static_cast<std::uint32_t>(offset) + static_cast<std::uint32_t>(count));
        std::int32_t negated = 0;
        do {
            negated = static_cast<std::int32_t>(static_cast<std::uint32_t>(count) - static_cast<std::uint32_t>(reduced));
            reduced = static_cast<std::int32_t>(static_cast<std::uint32_t>(reduced) - static_cast<std::uint32_t>(count));
        } while (reduced >= count);
        auto const clamped = reduced > 0 ? reduced : 0;
        auto const sum = static_cast<std::int32_t>(static_cast<std::uint32_t>(clamped) + static_cast<std::uint32_t>(negated));
        auto const adjusted = static_cast<std::uint32_t>(sum) - (sum != 0 ? 1u : 0u);
        auto const divisor = static_cast<std::uint32_t>(count) > 1 ? static_cast<std::uint32_t>(count) : 1u;
        auto const quotient = adjusted / divisor + (sum != 0 ? 1u : 0u);
        return static_cast<std::int32_t>(quotient * static_cast<std::uint32_t>(count) + static_cast<std::uint32_t>(reduced));
    }
    auto const checked = offset >= 0 ? offset : -1;
    return count > offset ? checked : -1;
}

void CustomTrack::detach_sections() {
    auto& part = segment_section_part();
    part.section.clear();
    part.section.release_devices();
    part.segment.clear();
    auto const count = static_cast<std::int32_t>(track_points.size());
    if (count < 1) {
        return;
    }
    for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
        auto const& points = track_points;
        ASSERT_VECTOR_INDEX(index, points.size());
        auto* const point = points[index].get();
        if (auto* const section_separator = point->as_section_separator_point(); section_separator != nullptr) {
            section_separator->section.clear();
            section_separator->section.release_devices();
            section_separator->segment.clear();
            continue;
        }
        if (auto* const separator = point->as_separator_point(); separator != nullptr) {
            separator->segment.clear();
        }
    }
}

namespace {
constexpr std::uint32_t SPECIAL_TRACK_CHANGED_CHANGES = 0x10;
}

void CustomTrack::set_next_special_track(NLSpecialTrack* special_track, std::int32_t connection) {
    next_special_track = special_track;
    next_connection_index = connection;
    const_cast<NLCoaster*>(owner_coaster)->add_changes(SPECIAL_TRACK_CHANGED_CHANGES);
}

void CustomTrack::set_previous_special_track(NLSpecialTrack* special_track, std::int32_t connection) {
    previous_special_track = special_track;
    previous_connection_index = connection;
    const_cast<NLCoaster*>(owner_coaster)->add_changes(SPECIAL_TRACK_CHANGED_CHANGES);
}

namespace {
constexpr std::uint32_t VERTEX_ADDED_CHANGES = 1;

constexpr std::int32_t VERTEX_LIMIT = 0x7ffffffe;

constexpr std::uint32_t VERTEX_REMOVED_CHANGES = 1;
}

void CustomTrack::insert_vertex(std::int32_t index, NLVertex* inserted) {
    ASSERT(index >= 0 && static_cast<std::size_t>(static_cast<std::uint32_t>(index)) <= vertices.size());
    ASSERT(static_cast<std::uint32_t>(index) < static_cast<std::uint32_t>(VERTEX_LIMIT));
    inserted->owner_track = this;
    vertices.insert(vertices.begin() + static_cast<std::uint32_t>(index), engine::IntrusivePointer<NLVertex>::retained(inserted));
    if (auto* const coaster = const_cast<NLCoaster*>(owner_coaster); coaster != nullptr) {
        coaster->add_changes(VERTEX_ADDED_CHANGES);
    }
}

void CustomTrack::add_vertex(std::int32_t index, engine::Vector3<double> const& position, bool strict, double weight) {
    engine::IntrusivePointer<NLVertex> const created{new NLVertex};
    auto clamped = position;
    clamp_to_park_bounds(clamped);
    created->position = clamped;
    created->weight = weight;
    created->strict = strict;
    ASSERT(index >= 0 && static_cast<std::size_t>(static_cast<std::uint32_t>(index)) <= vertices.size());
    ASSERT(static_cast<std::uint32_t>(index) < static_cast<std::uint32_t>(VERTEX_LIMIT));
    created->owner_track = this;
    vertices.insert(vertices.begin() + static_cast<std::uint32_t>(index), created);
    if (auto* const coaster = const_cast<NLCoaster*>(owner_coaster); coaster != nullptr) {
        coaster->add_changes(VERTEX_ADDED_CHANGES);
    }
}

void CustomTrack::remove_vertex(std::int32_t index) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, vertices.size());
    auto const target = vertices.begin() + static_cast<std::ptrdiff_t>(position);
    (*target)->owner_track = nullptr;
    vertices.erase(target);
    if (auto* const coaster = const_cast<NLCoaster*>(owner_coaster); coaster != nullptr) {
        coaster->add_changes(VERTEX_REMOVED_CHANGES);
    }
}

std::int32_t CustomTrack::vertex_index(NLVertex const* searched) const {
    for (std::size_t index = 0; index != vertices.size(); ++index) {
        if (vertices[index].get() == searched) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

void CustomTrack::matrix_at(TrackTrace trace_index, StepCoord coord, [[maybe_unused]] bool in_world_space,
                              engine::Matrix4x3rm<double>& matrix) const {
    ASSERT(trace_index <= TrackTrace::station_spline);
    ASSERT(owner_coaster == nullptr || !owner_coaster->step_point_pos_and_length_update_only);
    trace(trace_index).matrix_at(step_points, closed_circuit, matrix, coord);
}

double CustomTrack::interval_coord_from_vertex_span_position(double position) const {
    auto const vertex_count = static_cast<std::int32_t>(vertices.size());
    auto const interval_count = static_cast<std::int32_t>(intervals.size());
    if (vertex_count < 2 || interval_count == 0) {
        return 0;
    }
    auto clamped_position = 0.0;
    if (!(position < 0) && !(static_cast<double>(vertex_count) <= position && closed_circuit)) {
        auto const last_vertex = static_cast<double>(vertex_count - 1);
        clamped_position = position;
        if (last_vertex < position && !closed_circuit) {
            clamped_position = last_vertex;
        }
    }
    auto found_interval = -1;
    if (interval_count >= 1) {
        auto const floor_position = static_cast<std::int32_t>(std::floor(clamped_position));
        auto found_distance = -1;
        for (auto index = 0; index < interval_count; ++index) {
            auto const first_vertex = intervals[static_cast<std::size_t>(index)].first_vertex_index;
            if (first_vertex > floor_position) {
                continue;
            }
            auto const distance = floor_position - first_vertex;
            if (found_interval == -1 || distance < found_distance) {
                found_distance = distance;
                found_interval = index;
            }
        }
    }
    auto interval_base = 0.0;
    std::ptrdiff_t interval_index = found_interval;
    auto first_vertex = 0;
    if (found_interval == -1) {
        ASSERT(closed_circuit);
        auto const& last_interval = intervals[static_cast<std::size_t>(interval_count - 1)];
        first_vertex = last_interval.first_vertex_index;
        ASSERT(last_interval.first_vertex_index + last_interval.vertex_count > vertex_count);
        clamped_position = clamped_position + static_cast<double>(vertex_count);
    } else {
        interval_base = static_cast<double>(found_interval);
        first_vertex = intervals[static_cast<std::size_t>(found_interval)].first_vertex_index;
    }
    auto const& divisor_interval = intervals.data()[interval_index];
    return (clamped_position - static_cast<double>(first_vertex)) / static_cast<double>(divisor_interval.vertex_count) + interval_base;
}

StepCoord CustomTrack::step_coord_from_vertex_span_position(double position) const {
    auto const interval_coord = interval_coord_from_vertex_span_position(position);
    auto const index = static_cast<std::int32_t>(std::floor(interval_coord));
    if (index < 0) {
        return {};
    }
    if (intervals.size() <= static_cast<std::size_t>(index)) {
        return {.value = static_cast<double>(static_cast<std::int32_t>(step_points.size()) - 1)};
    }
    auto const fraction = interval_coord - static_cast<double>(index);
    auto const& interval = intervals[static_cast<std::size_t>(index)];
    return {.value = fraction * static_cast<double>(interval.step_count) + static_cast<double>(interval.first_step_index)};
}

double CustomTrack::vertex_span_position_from_interval_coord(double interval_coord) const {
    auto const interval_count = static_cast<std::int32_t>(intervals.size());
    if (interval_count == 0) {
        return 0;
    }
    if (interval_coord <= 0) {
        return static_cast<double>(intervals.front().first_vertex_index);
    }
    auto const vertex_count = static_cast<std::int32_t>(vertices.size());
    auto position = 0.0;
    if (static_cast<double>(interval_count) <= interval_coord) {
        auto const& last_interval = intervals[static_cast<std::size_t>(interval_count - 1)];
        position = static_cast<double>(last_interval.first_vertex_index + last_interval.vertex_count);
    } else {
        auto const index = static_cast<std::int32_t>(std::floor(interval_coord));
        ASSERT(index >= 0 && index < interval_count);
        auto const fraction = interval_coord - static_cast<double>(index);
        auto const& interval = intervals[static_cast<std::size_t>(index)];
        position = fraction * static_cast<double>(interval.vertex_count) + static_cast<double>(interval.first_vertex_index);
    }
    if (closed_circuit && position >= static_cast<double>(vertex_count)) {
        position = position - static_cast<double>(vertex_count);
    }
    return position;
}

double CustomTrack::vertex_span_position_from_step_coord(StepCoord coord) const {
    if (coord.value <= 0) {
        return vertex_span_position_from_interval_coord(0);
    }
    auto interval_coord = 0.0;
    auto const last_step = static_cast<double>(static_cast<std::int32_t>(step_points.size()) - 1);
    if (coord.value >= last_step) {
        interval_coord = static_cast<double>(intervals.size());
    } else {
        auto const found = std::lower_bound(intervals.begin(), intervals.end(), coord,
                                            [](TrackInterval const& interval, StepCoord const& step_coord) {
                                                return interval.first_step_index < step_coord.ceiling();
                                            });
        auto const index = static_cast<std::int32_t>(found - intervals.begin());
        if (index != 0) {
            auto const& interval = intervals[static_cast<std::size_t>(index - 1)];
            auto const first_step = static_cast<double>(interval.first_step_index);
            ASSERT(coord.value >= first_step);
            ASSERT(coord.value <= static_cast<double>(interval.first_step_index + interval.step_count));
            interval_coord = (coord.value - first_step) / static_cast<double>(interval.step_count) + static_cast<double>(index - 1);
        }
    }
    return vertex_span_position_from_interval_coord(interval_coord);
}

void CustomTrack::four_dimensional_parameter_and_sky_light_factor_at(double* four_dimensional_parameter, float* sky_light_factor,
                                                                        StepCoord coord) const {
    auto const count = static_cast<std::int32_t>(step_points.size());
    if (count == 0) {
        if (four_dimensional_parameter != nullptr) {
            *four_dimensional_parameter = owner_coaster != nullptr ? owner_coaster->default_four_dimensional_parameter : 0;
        }
        if (sky_light_factor != nullptr) {
            *sky_light_factor = 1;
        }
        return;
    }
    auto const index = coord.floor();
    auto const fraction = coord.fraction();
    auto boundary = [&](StepPoint const& step_point) {
        if (four_dimensional_parameter != nullptr) {
            *four_dimensional_parameter = step_point.four_dimensional_parameter;
        }
        if (sky_light_factor != nullptr) {
            *sky_light_factor = step_point.sky_light_factor;
        }
    };
    if (index < 0) {
        boundary(step_points.front());
        return;
    }
    if (index >= count - 1) {
        boundary(step_points[static_cast<std::size_t>(count - 1)]);
        return;
    }
    auto point = [&](std::int32_t point_index) -> StepPoint const& {
        return step_points[static_cast<std::size_t>(point_index)];
    };
    auto const& current = point(index);
    auto const& following = point(index + 1);
    if (four_dimensional_parameter != nullptr) {
        auto const before = index != 0 ? point(index - 1).four_dimensional_parameter : current.four_dimensional_parameter;
        auto const after = index < count - 2 ? point(index + 2).four_dimensional_parameter : following.four_dimensional_parameter;
        *four_dimensional_parameter = engine::Spline::interpolate_monotone_catmull_rom(fraction, before, current.four_dimensional_parameter,
                                                                                     following.four_dimensional_parameter, after);
    }
    if (sky_light_factor != nullptr) {
        *sky_light_factor = static_cast<float>(static_cast<double>(current.sky_light_factor) * (1 - fraction) +
                                               fraction * static_cast<double>(following.sky_light_factor));
    }
}

BaseTrack* CustomTrack::next_base_track() const {
    if (closed_circuit) {
        return const_cast<CustomTrack*>(this);
    }
    auto const* const special_track = next_special_track;
    if (special_track == nullptr) {
        return nullptr;
    }
    auto const connection_position = static_cast<std::size_t>(static_cast<std::int64_t>(next_connection_index));
    auto const connection_count = special_track->previous_connections.size();
    ASSERT_VECTOR_INDEX(connection_position, connection_count);
    auto const branch = static_cast<std::size_t>(static_cast<std::int64_t>(special_track->previous_connections[connection_position].branch));
    if (static_cast<std::int32_t>(branch) == -1) {
        return nullptr;
    }
    auto const branch_count = special_track->branch_tracks.size();
    ASSERT_VECTOR_INDEX(branch, branch_count);
    return special_track->branch_tracks[branch].get();
}

BaseTrack* CustomTrack::previous_base_track() const {
    if (closed_circuit) {
        return const_cast<CustomTrack*>(this);
    }
    auto const* const special_track = previous_special_track;
    if (special_track == nullptr) {
        return nullptr;
    }
    auto const connection_position = static_cast<std::size_t>(static_cast<std::int64_t>(previous_connection_index));
    auto const connection_count = special_track->next_connections.size();
    ASSERT_VECTOR_INDEX(connection_position, connection_count);
    auto const branch = static_cast<std::size_t>(static_cast<std::int64_t>(special_track->next_connections[connection_position].branch));
    if (static_cast<std::int32_t>(branch) == -1) {
        return nullptr;
    }
    auto const branch_count = special_track->branch_tracks.size();
    ASSERT_VECTOR_INDEX(branch, branch_count);
    return special_track->branch_tracks[branch].get();
}

namespace {
NLVertex const& vertex_at(std::vector<engine::IntrusivePointer<NLVertex>> const& vertices, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, vertices.size());
    return *vertices[index];
}
}

void CustomTrack::compute_step_point_positions() {
    step_points.clear();
    auto const interval_count = static_cast<std::int32_t>(intervals.size());
    if (interval_count == 0) {
        if (static_cast<std::uint32_t>(vertices.size()) == 1) {
            step_points.resize(1);
            step_points[0].initialize(vertex_at(vertices, 0).position);
        }
    } else if (interval_count >= 1) {
        std::size_t total_step_count = 0;
        for (auto interval_index = 0; interval_index < interval_count; ++interval_index) {
            total_step_count = static_cast<std::size_t>(static_cast<std::int64_t>(intervals[interval_index].step_count)) + total_step_count + 1;
            if (total_step_count >= INT32_MAX) {
                engine::throw_runtime_exception("Too many steps");
            }
        }
        step_points.reserve(total_step_count);
        for (auto interval_index = 0; interval_index < interval_count; ++interval_index) {
            auto const first_step_index = interval_index == 0 ? 0 : static_cast<std::int32_t>(step_points.size()) - 1;
            auto& interval = intervals[interval_index];
            auto const step_count = interval.step_count;
            interval.first_step_index = first_step_index;
            if (step_count < 0) {
                continue;
            }
            auto const reciprocal_step_count = 1.0 / static_cast<double>(step_count);
            for (auto step = 0;; ++step) {
                auto normalized_length = 0.0;
                auto const shared_with_previous = step == 0 && !step_points.empty();
                if (step != 0) {
                    normalized_length = step < step_count ? reciprocal_step_count * static_cast<double>(step) : 1.0;
                }
                if (!shared_with_previous) {
                    if (step_points.size() >= INT32_MAX - 1) {
                        engine::throw_runtime_exception("Too many steps");
                    }
                    auto const parameter = interval.invert_arc_length(normalized_length);
                    auto& step_point = step_points.emplace_back();
                    step_point.initialize(interval.evaluate(parameter));
                }
                if (step == step_count) {
                    break;
                }
            }
        }
    }
    if (closed_circuit && step_points.size() >= 2) {
        step_points.back() = step_points.front();
    }
}

void CustomTrack::compute_parallel_transport() {
    auto const count = static_cast<std::int32_t>(step_points.size());
    auto point = [&](std::int32_t index) -> StepPoint& {
        return step_points[static_cast<std::size_t>(index)];
    };
    auto closed_with_wrap = [&] {
        return closed_circuit && count >= 3;
    };
    engine::Vector3<double> incoming;
    for (auto index = 0; index < count; ++index) {
        if (index == 0) {
            auto frame = engine::Matrix4x3rm<double>::identity();
            if (count != 1) {
                if (previous_special_track != nullptr) {
                    frame = previous_special_track->connection_frame(previous_special_track->next_connections, previous_connection_index);
                } else {
                    auto const direction = closed_with_wrap() ? point(1).position - point(count - 2).position : point(1).position - point(0).position;
                    horizontal_frame_from_direction(direction, frame, 0);
                }
            }
            point(0).orientation.set_from_matrix(frame);
            continue;
        }
        if (index == 1) {
            engine::Vector3<double> direction;
            if (closed_with_wrap()) {
                direction = point(1).position - point(count - 2).position;
            } else if (previous_special_track != nullptr) {
                direction = travel_direction(previous_special_track->connection_frame(previous_special_track->next_connections, previous_connection_index));
            } else {
                direction = point(1).position - point(0).position;
            }
            incoming = engine::normalized(direction);
        }
        engine::Vector3<double> direction;
        if (index < count - 1) {
            direction = point(index + 1).position - point(index - 1).position;
        } else if (closed_with_wrap()) {
            direction = point(1).position - point(index - 1).position;
        } else if (next_special_track != nullptr) {
            direction = travel_direction(
                next_special_track->connection_frame(next_special_track->previous_connections, next_connection_index));
        } else {
            direction = point(index).position - point(index - 1).position;
        }
        point(index).transport_orientation(point(index - 1), incoming, engine::normalized(direction));
    }
}

void CustomTrack::release_pick_objects() {
    for (auto const& hosted_object : hosted_objects) {
        hosted_object->remove_from_octree();
    }
    hosted_objects.clear();
}

CustomTrack::CustomTrack(NLCoaster* coaster)
    : owner_coaster(coaster), segment_section{.section = NLSection{coaster != nullptr ? coaster->unnamed_section_name() : std::string()}} {
    segment_section.segment.section = nullptr;
    next_special_track = nullptr;
    next_connection_index = -1;
    previous_special_track = nullptr;
    previous_connection_index = -1;
    pick_object.reset(new CustomTrackPickObject);
    pick_object->base_track = this;
    start_roll_point.reset(new RollPoint(0, 0, false, false));
    start_roll_point->base_track = this;
    start_roll_point->is_track_start = true;
    end_roll_point.reset(new RollPoint(0, 0, false, false));
    end_roll_point->base_track = this;
    end_roll_point->is_track_end = true;
    flagged_for_rebuild = false;
}

CustomTrack::~CustomTrack() {
    release_pick_objects();
    pick_object->base_track = nullptr;
    pick_object.reset();
    start_roll_point->base_track = nullptr;
    end_roll_point->base_track = nullptr;
    for (auto const& vertex : vertices) {
        vertex->owner_track = nullptr;
    }
}

namespace {
void sort_points_stably(std::vector<TrackPoint*>& points) {
    std::ranges::stable_sort(points, VertexSpanPositionLess{});
}

void erase_duplicate_positions(std::vector<TrackPoint*>& points, bool closed_circuit) {
    auto const count = static_cast<std::int32_t>(points.size());
    if (count < 1) {
        return;
    }
    for (std::uint64_t index = static_cast<std::uint32_t>(count) - 1;; --index) {
        auto const position = static_cast<std::uint32_t>(index);
        auto erased = false;
        if (index != 0 && points[position]->vertex_span_position == points[position - 1]->vertex_span_position) {
            erased = true;
        } else if (!closed_circuit && points[position]->vertex_span_position == 0.0) {
            erased = true;
        }
        if (erased) {
            points.erase(points.begin() + position);
        }
        if (index + 1 <= 1) {
            return;
        }
    }
}

template <typename Cast>
void collect_points(CustomTrack& track, Cast cast) {
    auto const count = static_cast<std::int32_t>(track.track_points.size());
    if (count < 1) {
        return;
    }
    auto const total = static_cast<std::uint32_t>(count);
    for (std::uint64_t index = 0; index != total; ++index) {
        auto* const point = track.track_point(static_cast<std::int32_t>(index));
        if (cast(point) != nullptr) {
            track.sorted_track_points.push_back(point);
        }
    }
}

bool wraps_over_end(double next_start, double start, std::int32_t count) {
    if (next_start < start) {
        return true;
    }
    return next_start == start && count == 1;
}

template <typename Item, bool number_segments>
void chain_ranges(CustomTrack& track, std::vector<Item*>& items) {
    auto const count = static_cast<std::int32_t>(items.size());
    if (count < 1) {
        return;
    }
    auto const total = static_cast<std::uint32_t>(count);
    auto const closed = track.closed_circuit;
    if constexpr (number_segments) {
        items[0]->pick_index = 1;
    }
    for (std::uint32_t index = 0; index + 1 < total; ++index) {
        auto* const current = items[index];
        auto* const next = items[index + 1];
        if constexpr (number_segments) {
            next->pick_index = static_cast<std::int64_t>(index) + 2;
        }
        auto const next_start = next->range.range_start.value;
        auto over_end = false;
        if (closed) {
            over_end = wraps_over_end(next_start, current->range.range_start.value, count);
        }
        current->range.range_end = {.value = next_start};
        current->range.range_over_end = over_end;
    }
    auto* const last = items[total - 1];
    if (!closed) {
        last->range.range_end = {.value = track.upper_step_coord().value};
        last->range.range_over_end = false;
        return;
    }
    auto const first_start = items[0]->range.range_start.value;
    auto const over_end = wraps_over_end(first_start, last->range.range_start.value, count);
    last->range.range_end = {.value = first_start};
    last->range.range_over_end = over_end;
}
}

void CustomTrack::build_sections() {
    sorted_track_points.clear();
    collect_points(*this, [](TrackPoint* point) { return point->as_section_separator_point(); });
    sort_points_stably(sorted_track_points);
    erase_duplicate_positions(sorted_track_points, closed_circuit);
    auto const closed = closed_circuit;
    auto const section_separators_empty = sorted_track_points.empty();
    auto const section_count = closed ? std::max<std::size_t>(sorted_track_points.size(), 1) : sorted_track_points.size() + 1;
    auto& part = segment_section_part();
    segmentation.closed_circuit = closed;
    segmentation.sections.clear();
    segmentation.sections.reserve(section_count);
    if (closed) {
        if (section_separators_empty) {
            segmentation.append_section(&part.section, {.value = 0.0});
        } else {
            auto const last_point = sorted_track_points.size();
            for (std::size_t index = 0; index != last_point;) {
                auto* const point = sorted_track_points[index];
                ++index;
                auto* const section = index == sorted_track_points.size() ? &part.section
                                                                           : &static_cast<SectionSeparatorPoint*>(point)->section;
                segmentation.append_section(section, this->step_coord_from_vertex_span_position(point->vertex_span_position));
            }
        }
    } else {
        segmentation.append_section(&part.section, {.value = 0.0});
        for (auto* const point : sorted_track_points) {
            segmentation.append_section(&static_cast<SectionSeparatorPoint*>(point)->section,
                                        this->step_coord_from_vertex_span_position(point->vertex_span_position));
        }
    }
    chain_ranges<NLSection, false>(*this, segmentation.sections);
    sorted_track_points.clear();
    collect_points(*this, [](TrackPoint* point) { return point->as_separator_point(); });
    auto const separators_empty = sorted_track_points.empty();
    auto const separator_count = sorted_track_points.size();
    auto const segments_use_own_segment = !closed || section_separators_empty;
    auto const segment_count = segments_use_own_segment ? separator_count + 1 : std::max<std::size_t>(separator_count, 1);
    segmentation.segments.clear();
    segmentation.segments.reserve(segment_count);
    sort_points_stably(sorted_track_points);
    erase_duplicate_positions(sorted_track_points, closed_circuit);
    if (segments_use_own_segment) {
        part.segment.section = &part.section;
        segmentation.append_segment(&part.segment, {.value = 0.0});
        auto* section = &part.section;
        for (auto* const point : sorted_track_points) {
            auto* const section_separator = point->as_section_separator_point();
            if (section_separator != nullptr) {
                section = &section_separator->section;
            }
            auto* const separator = static_cast<SegmentSeparatorPoint*>(point);
            separator->segment.section = section;
            segmentation.append_segment(&separator->segment, this->step_coord_from_vertex_span_position(point->vertex_span_position));
        }
    } else if (separators_empty) {
        part.segment.section = &part.section;
        segmentation.append_segment(&part.segment, {.value = 0.0});
    } else if (!sorted_track_points.empty()) {
        auto* section = &part.section;
        auto const end = sorted_track_points.size();
        for (std::size_t index = 0; index != end;) {
            auto* const point = sorted_track_points[index];
            auto* const section_separator = point->as_section_separator_point();
            if (section_separator != nullptr) {
                section = &part.section;
                if (static_cast<std::int32_t>(segmentation.sections.size()) >= 1) {
                    section = &section_separator->section;
                    auto found = false;
                    for (auto* const candidate : segmentation.sections) {
                        if (section == candidate) {
                            found = true;
                            break;
                        }
                    }
                    if (!found) {
                        section = &part.section;
                    }
                }
            }
            ++index;
            auto* const separator = static_cast<SegmentSeparatorPoint*>(point);
            Segment* segment = nullptr;
            if (index == sorted_track_points.size()) {
                part.segment.section = section;
                separator->segment.section = nullptr;
                segment = &part.segment;
            } else {
                separator->segment.section = section;
                segment = &separator->segment;
            }
            segmentation.append_segment(segment, this->step_coord_from_vertex_span_position(point->vertex_span_position));
        }
    }
    chain_ranges<Segment, true>(*this, segmentation.segments);
}

namespace {
constexpr std::int32_t MINIMUM_CLOSED_CIRCUIT_VERTEX_COUNT = 4;

TrackInterval& append_default_interval(std::vector<TrackInterval>& intervals) {
    return intervals.emplace_back();
}

std::int32_t wrapped_or_clamped(std::int32_t index, std::int32_t count, bool closed_circuit) {
    if (count != 0 && closed_circuit) {
        while (index >= count) {
            index -= count;
        }
        while (index < 0) {
            index += count;
        }
        return index;
    }
    return index >= 0 && index < count ? index : -1;
}

std::int32_t positive_modulo(std::int32_t index, std::int32_t count) {
    while (index < 0) {
        index += count;
    }
    while (index >= count) {
        index -= count;
    }
    return index;
}
}

NLCoaster const* CustomTrack::coaster() const {
    return owner_coaster;
}

CustomTrack const* CustomTrack::as_custom_track() const {
    return this;
}

NLVertex* CustomTrack::vertex(std::int32_t index) const {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, vertices.size());
    return vertices[position].get();
}

void CustomTrack::append_linear_interval(std::int32_t from, std::int32_t to) {
    auto const count = static_cast<std::int32_t>(vertices.size());
    auto const first = wrapped_or_clamped(from, count, closed_circuit);
    auto const last = wrapped_or_clamped(to, count, closed_circuit);
    auto span = last - first;
    if (span == 0) {
        return;
    }
    if (span < 0 && closed_circuit) {
        span += count;
    }
    if (span < 1) {
        return;
    }
    auto& interval = append_default_interval(intervals);
    interval.first_vertex_index = first;
    interval.vertex_count = span;
    interval.control_points[0] = vertex(first)->position;
    interval.weights[0] = 1;
    interval.control_points[1] = vertex(last)->position;
    interval.weights[1] = 1;
    interval.knots[0] = 0;
    interval.knots[1] = 1;
    interval.prepare(1);
}

void CustomTrack::append_curved_intervals(std::int32_t from, std::int32_t to) {
    auto const count = static_cast<std::int32_t>(vertices.size());
    auto const first = wrapped_or_clamped(from, count, closed_circuit);
    auto const last = wrapped_or_clamped(to, count, closed_circuit);
    auto span = last - first;
    if (span <= 0 && closed_circuit) {
        span += count;
    }
    auto vertex_after = [&](std::int32_t offset) -> NLVertex const& {
        return *vertex(wrapped_or_clamped(first + offset, static_cast<std::int32_t>(vertices.size()), closed_circuit));
    };
    if (span == 3) {
        auto& interval = append_default_interval(intervals);
        interval.knots = {0, 0, 0, 1, 1, 1};
        interval.first_vertex_index = first;
        interval.vertex_count = 3;
        for (std::size_t point = 0; point < 4; ++point) {
            interval.take_vertex(point, vertex_after(static_cast<std::int32_t>(point)));
        }
        interval.prepare(3);
        return;
    }
    if (span == 2) {
        auto& interval = append_default_interval(intervals);
        interval.knots[0] = 0;
        interval.knots[1] = 0;
        interval.knots[2] = 1;
        interval.knots[3] = 1;
        interval.first_vertex_index = first;
        interval.vertex_count = 2;
        for (std::size_t point = 0; point < 3; ++point) {
            auto const index = positive_modulo(first + static_cast<std::int32_t>(point), static_cast<std::int32_t>(vertices.size()));
            interval.take_vertex(point, *vertex(index));
        }
        interval.prepare(2);
        return;
    }
    if (span == 1) {
        append_linear_interval(first, last);
        return;
    }
    if (span < 4) {
        return;
    }
    auto const last_interval = span - 3;
    for (auto interval_index = 0;; ++interval_index) {
        auto& interval = append_default_interval(intervals);
        auto first_vertex = interval_index + first;
        auto vertex_count = 2;
        if (interval_index != 0) {
            first_vertex = first_vertex + 1;
            if (interval_index < last_interval) {
                vertex_count = 1;
            }
        }
        interval.first_vertex_index = wrapped_or_clamped(first_vertex, static_cast<std::int32_t>(vertices.size()), closed_circuit);
        interval.vertex_count = vertex_count;
        if (interval_index == 1) {
            interval.knots[0] = -1;
            interval.knots[1] = -1;
        } else if (interval_index == 0) {
            interval.knots[0] = 0;
            interval.knots[1] = 0;
        } else {
            interval.knots[0] = -2;
            interval.knots[1] = -1;
        }
        interval.knots[2] = 0;
        interval.knots[3] = 1;
        if (interval_index == last_interval) {
            interval.knots[4] = 1;
            interval.knots[5] = 1;
        } else {
            interval.knots[4] = 2;
            interval.knots[5] = interval_index == last_interval - 1 ? 2 : 3;
        }
        for (std::size_t point = 0; point < 4; ++point) {
            interval.take_vertex(point, vertex_after(interval_index + static_cast<std::int32_t>(point)));
        }
        interval.prepare(3);
        if (interval_index == last_interval) {
            return;
        }
    }
}

void CustomTrack::append_run_intervals(std::int32_t start, std::int32_t walk_count) {
    if (vertices.size() < 2) {
        return;
    }
    auto const first = wrapped_or_clamped(start, static_cast<std::int32_t>(vertices.size()), closed_circuit);
    auto const* first_vertex = vertex(first);
    if (walk_count < 2) {
        return;
    }
    auto strict_for_walk_step = [&](std::int32_t absolute) {
        auto const count = static_cast<std::int32_t>(vertices.size());
        if (count != 0 && closed_circuit) {
            return vertex(wrapped_or_clamped(absolute, count, closed_circuit))->strict;
        }
        auto const index = wrapped_or_clamped(absolute, count, false);
        if (!closed_circuit) {
            auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
            if (index == 0 || position == vertices.size() - 1) {
                return false;
            }
            if (index == 1 && previous_special_track != nullptr) {
                return false;
            }
            if (next_special_track != nullptr && position == vertices.size() - 2) {
                return false;
            }
        }
        return vertex(index)->strict;
    };
    auto in_strict_run = first_vertex->strict;
    auto run_start = 0;
    for (auto step = 1; step != walk_count; ++step) {
        auto const strict = strict_for_walk_step(step + first);
        auto const last_step = step == walk_count - 1;
        if (in_strict_run) {
            if (strict || last_step) {
                if (last_step) {
                    append_linear_interval(run_start + first, step + first);
                }
                continue;
            }
            auto const previous = step - 1;
            if (run_start != previous) {
                append_linear_interval(run_start + first, previous + first);
            }
            run_start = previous;
            in_strict_run = false;
            continue;
        }
        if (strict) {
            append_curved_intervals(run_start + first, step + first);
            in_strict_run = true;
            run_start = step;
            continue;
        }
        if (last_step) {
            append_curved_intervals(run_start + first, step + first);
        }
    }
}

void CustomTrack::build_intervals() {
    intervals.clear();
    auto const vertex_total = vertices.size();
    auto const count = static_cast<std::int32_t>(vertex_total);
    if (!closed_circuit) {
        append_run_intervals(0, count);
        return;
    }
    ASSERT(count >= MINIMUM_CLOSED_CIRCUIT_VERTEX_COUNT);
    auto const loop_count = static_cast<std::uint32_t>(vertex_total);
    std::int32_t strict_count = 0;
    for (std::uint32_t index = 0; index < loop_count; ++index) {
        strict_count += vertices[index]->strict;
    }
    if (strict_count == 0 || count - strict_count < 3) {
        for (std::uint32_t index = 0; index < loop_count; ++index) {
            auto& interval = append_default_interval(intervals);
            auto const first = static_cast<std::int32_t>(index);
            for (std::size_t point = 0; point < 4; ++point) {
                auto const vertex_index = wrapped_or_clamped(first - 1 + static_cast<std::int32_t>(point),
                                                             static_cast<std::int32_t>(vertices.size()), closed_circuit);
                interval.take_vertex(point, *vertex(vertex_index));
            }
            interval.first_vertex_index = first;
            interval.vertex_count = 1;
            interval.knots = {-2, -1, 0, 1, 2, 3};
            interval.prepare(3);
        }
        return;
    }
    for (std::uint32_t index = 0; index < loop_count; ++index) {
        if (!vertices[index]->strict) {
            continue;
        }
        auto const next = index == loop_count - 1 ? 0 : index + 1;
        if (vertices[next]->strict) {
            continue;
        }
        append_run_intervals(static_cast<std::int32_t>(index), count + 1);
        std::sort(intervals.begin(), intervals.end(), FirstVertexIndexLess{});
        break;
    }
    auto const interval_count = intervals.size();
    ASSERT(interval_count < std::size_t(INT32_MAX));
    if (intervals.empty()) {
        return;
    }
    auto& last = intervals[static_cast<std::uint32_t>(interval_count - 1)];
    auto const last_vertex_count = last.vertex_count;
    auto const first_vertex = last.first_vertex_index;
    auto const overhang = first_vertex + last_vertex_count - count;
    if (overhang <= 0) {
        return;
    }
    auto split_parameter_range = [&](std::int32_t order, std::int32_t remaining_count, double split, std::int32_t split_count) {
        last.vertex_count = remaining_count;
        last.parameter_start = 0;
        last.parameter_end = split;
        last.prepare(order);
        auto copy = last;
        copy.first_vertex_index = 0;
        copy.vertex_count = split_count;
        copy.parameter_start = split;
        copy.parameter_end = 1;
        copy.prepare(order);
        intervals.insert(intervals.begin(), copy);
    };
    if (last.order == 1) {
        last.vertex_count = last_vertex_count - overhang;
        last.control_points[1] = vertex(0)->position;
        auto copy = last;
        copy.first_vertex_index = 0;
        copy.vertex_count = overhang;
        copy.control_points[0] = vertex(0)->position;
        copy.control_points[1] = vertex(overhang)->position;
        copy.prepare(1);
        intervals.insert(intervals.begin(), copy);
        return;
    }
    if (last.order == 3) {
        if (first_vertex == count - 1 && last_vertex_count == 2) {
            split_parameter_range(3, 1, 0.5, 1);
        } else if (first_vertex == count - 2 && last_vertex_count == 3) {
            split_parameter_range(3, 2, 2.0 / 3.0, 1);
        } else if (first_vertex == count - 1 && last_vertex_count == 3) {
            split_parameter_range(3, 1, 1.0 / 3.0, 2);
        }
        return;
    }
    if (last.order == 2 && first_vertex == count - 1 && last_vertex_count == 2) {
        split_parameter_range(2, 1, 0.5, 1);
    }
}

void CustomTrack::add_scene_object(engine::GameObject* object) {
    if (object == nullptr) {
        return;
    }
    hosted_objects.push_back(engine::IntrusivePointer<engine::GameObject>::retained(object));
    object->add_to_octree();
}

void CustomTrack::close(bool closed) {
    if (closed_circuit == closed) {
        return;
    }
    closed_circuit = closed;
    std::uint32_t const changes = 0x10;
    const_cast<NLCoaster*>(owner_coaster)->add_changes(changes);
}

std::int32_t CustomTrack::roll_point_index(RollPoint const* point, bool include_start, bool include_end) const {
    auto const count = roll_point_count(include_start, include_end);
    for (std::int32_t index = 0; index < count; ++index) {
        if (roll_point(index, include_start, include_end) == point) {
            return index;
        }
    }
    return -1;
}
}
