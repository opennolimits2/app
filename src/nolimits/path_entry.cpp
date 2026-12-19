#include "nolimits/paths.hpp"

#include "engine/allege.hpp"
#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "engine/intersection.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/commands/add_path_command.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/path_geometry.hpp"
#include "nolimits/terrain.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace nolimits {
engine::AxisAlignedBoundingBox PathEntry::padded_path_box(float margin) const {
    auto box = bounds;
    box.half_extents.x = box.half_extents.x + margin;
    box.half_extents.z = box.half_extents.z + margin;
    box.half_extents.y = 1.0f;
    box.center.y = 0;
    return box;
}

std::optional<PathCentreLineHit> PathEntry::centre_line_hit(engine::Vector3<float> const& point, float margin) const {
    auto const ground_point = engine::Vector3<float>{.x = point.x, .y = 0, .z = point.z};
    auto const& line = outlines.centre_line;
    if (!padded_path_box(margin).is_point_inside(ground_point) || line.size() < 2) {
        return std::nullopt;
    }
    std::optional<PathCentreLineHit> nearest;
    for (auto index = std::size_t{0}; index + 1 < line.size(); ++index) {
        auto const from = line[index];
        auto const to = line[index + 1];
        auto const start = engine::Vector3<float>{.x = from.x, .y = 0, .z = from.z};
        auto const direction = engine::Vector3<float>{.x = to.x - from.x, .y = 0, .z = to.z - from.z};
        float parameter;
        auto const squared_distance = engine::squared_distance_to_segment(ground_point, start, direction, parameter);
        if (!nearest || squared_distance < nearest->squared_distance) {
            nearest = PathCentreLineHit{.squared_distance = squared_distance, .height = parameter * (to.y - from.y) + from.y};
        }
    }
    return nearest;
}

bool PathEntry::owns(engine::GameObject const* object) const {
    return game_object.get() == object || static_cast<void const*>(secondary_object.get()) == static_cast<void const*>(object);
}

namespace {
constexpr auto MERGE_HORIZONTAL_LIMIT = 0.0025000002f;

constexpr auto HALF = 0.5f;

struct NearestEnd {
    PathCurbSegment* segment = nullptr;
    std::uint32_t side = 0;
};

bool within_limits(engine::Vector3<float> const& point, engine::Vector3<float> const& other, float horizontal_limit, float& total) {
    if (!(std::fabs(point.y - other.y) < 0.02f)) {
        return false;
    }
    auto const difference_x = point.x - other.x;
    auto const difference_z = point.z - other.z;
    auto const difference_z_squared = difference_z * difference_z;
    auto const horizontal = difference_x * difference_x + difference_z_squared;
    if (!(horizontal < horizontal_limit)) {
        return false;
    }
    auto const difference_y = point.y - other.y;
    auto const difference_y_squared = difference_y * difference_y;
    total = difference_y_squared + horizontal;
    return true;
}

template <typename Skip>
NearestEnd find_nearest_open_end(std::vector<PathCurbSegment>& segments, PathCurbSegment const* self, engine::Vector3<float> const& point,
                                 float horizontal_limit, Skip skip) {
    NearestEnd nearest;
    auto best = std::numeric_limits<float>::max();
    auto const consider = [&](PathCurbSegment* other, std::uint32_t side, engine::Vector3<float> const& candidate) {
        auto total = 0.0f;
        if (!within_limits(point, candidate, horizontal_limit, total)) {
            return;
        }
        if (total < best || nearest.segment == nullptr) {
            nearest = {.segment = other, .side = side};
            best = total;
        }
    };
    for (auto& other : segments) {
        if (&other == self || skip(other)) {
            continue;
        }
        if (other.start_open) {
            consider(&other, 0, other.start);
        }
        if (other.end_open) {
            consider(&other, 1, other.end);
        }
    }
    return nearest;
}

void merge_points(engine::Vector3<float>& first, engine::Vector3<float>& second) {
    auto const z = (first.z + second.z) * HALF;
    auto const x = (first.x + second.x) * HALF;
    auto const y = (first.y + second.y) * HALF;
    first = {.x = x, .y = y, .z = z};
    second = {.x = x, .y = y, .z = z};
}
}

void PathEntry::merge_curb_segment_ends(std::vector<PathCurbSegment>* segments, std::int32_t index) {
    auto* const end = segments->data() + segments->size();
    for (auto* segment = segments->data(); segment != end; ++segment) {
        if (segment->path_index != index) {
            break;
        }
        auto const same_index = [index](PathCurbSegment const& other) { return other.path_index == index; };
        if (segment->start_open) {
            auto const nearest = find_nearest_open_end(*segments, segment, segment->start, MERGE_HORIZONTAL_LIMIT, same_index);
            if (nearest.segment != nullptr) {
                merge_points(segment->start, nearest.segment->point_of_side(nearest.side));
                nearest.segment->open_of_side(nearest.side) = false;
                segment->start_open = false;
            }
        }
        if (segment->end_open) {
            auto const nearest = find_nearest_open_end(*segments, segment, segment->end, MERGE_HORIZONTAL_LIMIT, same_index);
            if (nearest.segment != nullptr) {
                merge_points(segment->end, nearest.segment->point_of_side(nearest.side));
                nearest.segment->open_of_side(nearest.side) = false;
                segment->end_open = false;
            }
        }
    }
    for (auto remaining = segments->size(); remaining != 0;) {
        --remaining;
        auto const& candidate = (*segments)[remaining];
        if (candidate.start.x != candidate.end.x || candidate.start.y != candidate.end.y || candidate.start.z != candidate.end.z) {
            continue;
        }
        segments->erase(segments->begin() + static_cast<std::ptrdiff_t>(remaining));
    }
}

void PathEntry::bridge_curb_segment_gaps(std::vector<PathCurbSegment>* segments, std::int32_t index) {
    std::vector<PathCurbSegment> bridges;
    auto* const end = segments->data() + segments->size();
    for (auto* segment = segments->data(); segment != end; ++segment) {
        if (segment->path_index != index) {
            break;
        }
        for (std::uint32_t side = 0; side != 2; ++side) {
            auto& open = segment->open_of_side(side);
            if (!open) {
                continue;
            }
            auto const& point = segment->point_of_side(side);
            auto const nearest = find_nearest_open_end(*segments, segment, point, 0.010000001f,
                                                       [index](PathCurbSegment const& other) { return other.path_index >= index; });
            if (nearest.segment == nullptr) {
                continue;
            }
            auto const target = nearest.segment->point_of_side(nearest.side);
            auto const difference_x = point.x - target.x;
            auto const difference_y = point.y - target.y;
            auto const difference_z = point.z - target.z;
            auto const difference_y_squared = difference_y * difference_y;
            auto sum = difference_x * difference_x + difference_y_squared;
            sum = difference_z * difference_z + sum;
            auto const distance = std::sqrt(sum);
            if (!(static_cast<double>(distance) >= 0.001)) {
                continue;
            }
            auto const start = point;
            auto& bridge = bridges.emplace_back();
            bridge.curb_material_index = nearest.segment->curb_material_index;
            bridge.path_index = index;
            bridge.start = start;
            bridge.end = target;
            nearest.segment->open_of_side(nearest.side) = false;
            open = false;
        }
    }
    segments->insert(segments->end(), bridges.begin(), bridges.end());
}

namespace {
constexpr auto CYLINDER_EXTENT = 0.4f;

constexpr auto MINIMUM_SPAN_LENGTH = 0x1p-22f;

constexpr engine::Vector3<float> UP_AXIS = {.x = 0.0f, .y = 1.0f, .z = 0.0f};

struct SpanMeasure {
    engine::Vector3<float> direction;
    float length = 0;
};

struct CoveredSpan {
    engine::Vector3<float> first;
    engine::Vector3<float> second;
};

SpanMeasure measure_span(engine::Vector3<float> const& from, engine::Vector3<float> const& to) {
    auto const delta_x = to.x - from.x;
    auto const delta_y = to.y - from.y;
    auto const delta_z = to.z - from.z;
    auto const length = std::sqrt(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z);
    SpanMeasure measure;
    if (!(length < MINIMUM_SPAN_LENGTH)) {
        auto const inverse = 1.0f / length;
        measure.direction = {.x = delta_x * inverse, .y = delta_y * inverse, .z = delta_z * inverse};
        measure.length = length;
    }
    return measure;
}

bool lies_along_span(SpanMeasure const& span, engine::Vector3<float> const& from, engine::Vector3<float> const& point) {
    auto const toward = measure_span(from, point);
    auto const alignment = engine::dot(span.direction, toward.direction);
    return !(alignment < 0.0f) && toward.length <= span.length;
}

bool lies_beyond_span(SpanMeasure const& span, engine::Vector3<float> const& from, engine::Vector3<float> const& point) {
    auto const toward = measure_span(from, point);
    auto const alignment = engine::dot(span.direction, toward.direction);
    return alignment < 0.0f || !(toward.length <= span.length);
}

std::optional<CoveredSpan> cover_with_cylinder(engine::Vector3<float> const& from, engine::Vector3<float> const& to, engine::Vector3<float> const& center,
                                               float radius) {
    auto const from_within = engine::point_within_cylinder(&from, &center, &UP_AXIS, radius, CYLINDER_EXTENT);
    auto const to_within = engine::point_within_cylinder(&to, &center, &UP_AXIS, radius, CYLINDER_EXTENT);
    if (from_within && to_within) {
        return CoveredSpan{.first = from, .second = to};
    }
    auto const span = measure_span(from, to);
    if (!(span.length >= MINIMUM_SPAN_LENGTH)) {
        return std::nullopt;
    }
    std::array<engine::Vector3<float>, 2> hits;
    auto const count = engine::intersect_line_cylinder(radius, CYLINDER_EXTENT, &from, &span.direction, &center, &UP_AXIS, hits.data());
    engine::Vector3<float> chosen;
    if (count == 2) {
        auto const& first_hit = hits.data()[0];
        auto const& second_hit = hits.data()[1];
        auto const first_inside = engine::same_vector(first_hit, from) || engine::same_vector(first_hit, to) || lies_along_span(span, from, first_hit);
        auto const second_outside = !(engine::same_vector(second_hit, from) || engine::same_vector(second_hit, to)) && lies_beyond_span(span, from, second_hit);
        if (first_inside && !second_outside) {
            auto const first_distance = engine::squared_distance(from, first_hit);
            auto const second_distance = engine::squared_distance(from, second_hit);
            if (first_distance < second_distance) {
                return CoveredSpan{.first = first_hit, .second = second_hit};
            }
            return CoveredSpan{.first = second_hit, .second = first_hit};
        }
        if (!first_inside && second_outside) {
            return std::nullopt;
        }
        chosen = first_inside ? first_hit : second_hit;
    } else {
        if (count != 1) {
            return std::nullopt;
        }
        chosen = hits.data()[0];
    }
    if (!(engine::same_vector(chosen, from) || engine::same_vector(chosen, to))) {
        auto const toward = measure_span(from, chosen);
        auto const alignment = engine::dot(span.direction, toward.direction);
        if (alignment < 0.0f) {
            return std::nullopt;
        }
        if (!(toward.length <= span.length)) {
            return std::nullopt;
        }
    }
    if (!(from_within || to_within)) {
        return std::nullopt;
    }
    if (from_within) {
        return CoveredSpan{.first = from, .second = chosen};
    }
    return CoveredSpan{.first = chosen, .second = to};
}

void snap_degenerate_segment(std::vector<PathCurbSegment>& segments, std::size_t position, bool& changed) {
    auto* const tiny = segments.data() + (position - 1);
    auto const middle_x = (tiny->end.x + tiny->start.x) * 0.5f;
    auto const middle_y = (tiny->end.y + tiny->start.y) * 0.5f;
    auto const middle_z = (tiny->end.z + tiny->start.z) * 0.5f;
    engine::Vector3<float> const middle = {.x = middle_x, .y = middle_y, .z = middle_z};
    for (auto other_position = segments.size(); other_position != 0; --other_position) {
        if (other_position == position) {
            continue;
        }
        auto* const other = segments.data() + (other_position - 1);
        if (engine::same_vector(other->start, tiny->start)) {
            other->start = middle;
            changed = true;
            continue;
        }
        if (engine::same_vector(other->end, tiny->start)) {
            other->end = middle;
            changed = true;
            continue;
        }
        if (engine::same_vector(other->start, tiny->end)) {
            other->start = middle;
            changed = true;
            continue;
        }
        if (engine::same_vector(other->end, tiny->end)) {
            other->end = middle;
            changed = true;
        }
    }
    segments.erase(segments.begin() + static_cast<std::ptrdiff_t>(position - 1));
}
}

void PathEntry::clip_pass_with_quads(Paths* manager, std::int32_t index, PathEntry* other, float margin) {
    auto& segments = curb_segments;
    for (auto const& quad : other->outlines.collision_quads) {
        std::array<engine::Plane<float>, 6> planes;
        auto const plane_count = quad.build_clip_planes(planes.data(), margin);
        if (segments.empty()) {
            continue;
        }
        for (auto position = segments.size(); position != 0; --position) {
            auto* const segment = segments.data() + (position - 1);
            engine::Vector3<float> clipped_from;
            engine::Vector3<float> clipped_to;
            if (!engine::clip_segment_to_planes(&segment->start, &segment->end, planes.data(), plane_count, &clipped_from, &clipped_to)) {
                continue;
            }
            apply_covered_span(manager, index, position, clipped_from, clipped_to);
        }
    }
}

void PathEntry::clip_pass_with_path_ends(Paths* manager, std::int32_t index, PathEntry* other, float radius) {
    auto& segments = curb_segments;
    for (auto pass = 0; pass != 2; ++pass) {
        auto const first_end = pass == 0;
        auto const base = first_end ? std::size_t{0} : std::size_t{3};
        auto const& positions = other->data.positions;
        engine::Vector3<float> const center = {
            .x = static_cast<float>(positions[base]), .y = static_cast<float>(positions[base + 1]), .z = static_cast<float>(positions[base + 2])};
        engine::Plane<float> const clip_plane = first_end ? other->outlines.start_plane : other->outlines.end_plane;
        if (segments.empty()) {
            continue;
        }
        for (auto position = segments.size(); position != 0; --position) {
            auto* const segment = segments.data() + (position - 1);
            engine::Vector3<float> clipped_from;
            engine::Vector3<float> clipped_to;
            if (!engine::clip_segment_to_planes(&segment->start, &segment->end, &clip_plane, 1, &clipped_from, &clipped_to)) {
                continue;
            }
            auto const covered = cover_with_cylinder(clipped_from, clipped_to, center, radius);
            if (!covered.has_value()) {
                continue;
            }
            apply_covered_span(manager, index, position, covered->first, covered->second);
        }
    }
}

void PathEntry::rebuild_cells(void*, std::int32_t index, Paths* manager) {
    for (auto const& object : owned_objects) {
        static_cast<engine::GameObject*>(object.get())->remove_from_octree();
    }
    owned_objects.clear();
    auto& segments = curb_segments;
    segments.clear();
    auto const& outline = outlines.outline;
    if (outline.empty()) {
        return;
    }
    auto const count = outline.size();
    if (count < 2) {
        return;
    }
    segments.reserve(count);
    float previous_x = 0;
    float previous_y = 0;
    float previous_z = 0;
    float accumulated_length = 0;
    for (std::size_t position = 0; position != count; ++position) {
        auto const next = position + 1 == count ? std::size_t{0} : position + 1;
        auto& segment = segments.emplace_back();
        segment.path_index = index;
        segment.curb_material_index = manager->entries[index].data.curb_material_index;
        ASSERT_VECTOR_INDEX(position, outline.size());
        segment.start = outline[position].position;
        ASSERT_VECTOR_INDEX(next, outline.size());
        segment.end = outline[next].position;
        auto const start_x = segment.start.x;
        if (position == 0) {
            previous_y = segment.start.y;
            previous_z = segment.start.z;
            accumulated_length = 0.0f;
            segment.accumulated_length = accumulated_length;
            previous_x = start_x;
            continue;
        }
        auto const delta_x = start_x - previous_x;
        auto const delta_y = segment.start.y - previous_y;
        auto const delta_z = segment.start.z - previous_z;
        auto const distance = std::sqrt(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z);
        accumulated_length = accumulated_length + distance;
        previous_z = segment.start.z;
        previous_y = segment.start.y;
        segment.accumulated_length = accumulated_length;
        previous_x = start_x;
    }
    auto* const entries_end = manager->entries.data() + manager->entries.size();
    std::int32_t other_index = 0;
    for (auto* other = manager->entries.data(); other != entries_end; ++other, ++other_index) {
        if (other == this) {
            continue;
        }
        if (!other->bounds.overlaps(bounds)) {
            continue;
        }
        auto const half_width = static_cast<double>(other->data.width) * 0.5;
        auto const shrunk_margin = static_cast<float>(half_width * 0.9995 - half_width);
        auto const margin = other_index > index ? 0.0f : shrunk_margin;
        if (!other->data.end_mode) {
            auto const grown_radius = half_width * 1.0001;
            auto const cap_radius = static_cast<double>(other->outlines.cap_radius) * 0.999;
            auto const radius = static_cast<float>(other_index > index ? grown_radius : cap_radius);
            clip_pass_with_path_ends(manager, index, other, radius);
        }
        clip_pass_with_quads(manager, index, other, margin);
    }
    auto changed = true;
    while (changed && !segments.empty()) {
        changed = false;
        for (auto position = segments.size(); position != 0; --position) {
            auto const* const candidate = segments.data() + (position - 1);
            auto const delta_x = candidate->end.x - candidate->start.x;
            auto const delta_y = candidate->end.y - candidate->start.y;
            auto const delta_z = candidate->end.z - candidate->start.z;
            auto const length_squared = delta_x * delta_x + delta_y * delta_y + delta_z * delta_z;
            if (!(length_squared < 9.0e-6f)) {
                continue;
            }
            snap_degenerate_segment(segments, position, changed);
        }
    }
    segments.shrink_to_fit();
    for (auto& segment : segments) {
        segment.start_open = true;
        for (auto& other : segments) {
            if (&other == &segment) {
                continue;
            }
            if (engine::same_vector(segment.start, other.start) || engine::same_vector(segment.start, other.end)) {
                segment.start_open = false;
                break;
            }
        }
        segment.end_open = true;
        for (auto& other : segments) {
            if (&other == &segment) {
                continue;
            }
            if (engine::same_vector(segment.end, other.start) || engine::same_vector(segment.end, other.end)) {
                segment.end_open = false;
                break;
            }
        }
    }
}

void PathEntry::apply_covered_span(Paths* manager, std::int32_t index, std::size_t position, engine::Vector3<float> const& first,
                                     engine::Vector3<float> const& second) {
    auto& segments = curb_segments;
    auto* const segment = segments.data() + (position - 1);
    auto const start_matches = engine::same_vector(first, segment->start);
    auto const end_matches = engine::same_vector(second, segment->end);
    if (start_matches && end_matches) {
        segments.erase(segments.begin() + static_cast<std::ptrdiff_t>(position - 1));
        return;
    }
    if (start_matches) {
        segment->start = second;
        return;
    }
    if (end_matches) {
        segment->end = first;
        return;
    }
    auto const curb_material_index = manager->entries[index].data.curb_material_index;
    auto const previous_end = segment->end;
    segment->end = first;
    auto& added = segments.emplace_back();
    added.start = second;
    added.end = previous_end;
    added.accumulated_length = 0.0f;
    added.path_index = index;
    added.curb_material_index = curb_material_index;
}

namespace {
constexpr float QUARTER = 0.25f;
}

void PathEntry::mark_covered_terrain_cells(Terrain const* terrain) {
    auto const quads = terrain->quads_per_dimension;
    ASSERT(quads == terrain->vertex_count_x - 1 && quads == terrain->vertex_count_z - 1);
    if (quads < 1) {
        return;
    }
    auto const spacing = static_cast<float>(terrain->vertex_spacing);
    float const half_spacing = spacing * 0.5f;
    float const radius = data.width * 0.5f + half_spacing;
    for (std::int32_t z = 0; z != quads; ++z) {
        for (std::int32_t x = 0; x != quads; ++x) {
            engine::Vertex lower_left;
            engine::Vertex lower_right;
            engine::Vertex upper_left;
            engine::Vertex upper_right;
            terrain->terrain_vertex(x, z, lower_left, true);
            terrain->terrain_vertex(x + 1, z, lower_right, true);
            terrain->terrain_vertex(x, z + 1, upper_left, true);
            terrain->terrain_vertex(x + 1, z + 1, upper_right, true);
            float sum_x = lower_left.position.x + lower_right.position.x;
            float sum_z = lower_left.position.z + lower_right.position.z;
            sum_x = sum_x + upper_left.position.x;
            sum_z = sum_z + upper_left.position.z;
            sum_x = sum_x + upper_right.position.x;
            sum_z = sum_z + upper_right.position.z;
            engine::AxisAlignedBoundingBox probe = bounds;
            probe.half_extents.x = radius + probe.half_extents.x;
            probe.half_extents.z = radius + probe.half_extents.z;
            engine::Vector3<float> const point = {.x = sum_x * QUARTER, .y = 0, .z = sum_z * QUARTER};
            probe.half_extents.y = 1.0f;
            probe.center.y = 0;
            if (!probe.is_point_inside(point)) {
                continue;
            }
            auto const point_count = outlines.centre_line.size();
            if (point_count < 2) {
                continue;
            }
            auto const* centre = outlines.centre_line.data();
            engine::Vector3<float> start = {.x = centre[0].x, .y = 0, .z = centre[0].z};
            float const direction_x = centre[1].x - centre[0].x;
            float const direction_z = centre[1].z - centre[0].z;
            engine::Vector3<float> direction = {.x = direction_x, .y = 0, .z = direction_z};
            float parameter;
            float nearest = engine::squared_distance_to_segment(point, start, direction, parameter);
            if (point_count != 2) {
                for (std::size_t index = 1; index != point_count - 1; ++index) {
                    centre = outlines.centre_line.data();
                    start = {.x = centre[index].x, .y = 0, .z = centre[index].z};
                    float const next_direction_x = centre[index + 1].x - centre[index].x;
                    float const next_direction_z = centre[index + 1].z - centre[index].z;
                    direction = {.x = next_direction_x, .y = 0, .z = next_direction_z};
                    float const distance = engine::squared_distance_to_segment(point, start, direction, parameter);
                    if (distance < nearest) {
                        nearest = distance;
                    }
                }
            }
            float const distance = std::sqrt(nearest);
            if (!(distance < radius)) {
                continue;
            }
            auto const pair = terrain->vertex_pair(x, z);
            release_cells.try_emplace({pair.tile, pair.local}, PathReleaseCell{.marked = true, .counted = false});
        }
    }
}

void PathEntry::swap_path_entries(PathEntry* second) {
    std::swap(secondary_object, second->secondary_object);
    std::swap(game_object, second->game_object);
    std::swap(data, second->data);
    std::swap(in_octree, second->in_octree);
    std::swap(rebuild_pending, second->rebuild_pending);
    std::swap(has_later_twin, second->has_later_twin);
    std::swap(bounds, second->bounds);
    std::swap(outlines.outline, second->outlines.outline);
    std::swap(outlines.centre_line, second->outlines.centre_line);
    std::swap(outlines.collision_quads, second->outlines.collision_quads);
    std::swap(outlines.start_plane, second->outlines.start_plane);
    std::swap(outlines.end_plane, second->outlines.end_plane);
    std::swap(outlines.cap_radius, second->outlines.cap_radius);
    std::swap(release_cells, second->release_cells);
    std::swap(owned_objects, second->owned_objects);
    std::swap(terrain_cell_indices, second->terrain_cell_indices);
    std::swap(curb_segments, second->curb_segments);
}

PathEntry::PathEntry() {
    data.path_material_index = 0xff;
    data.curb_material_index = 0xff;
    data.adjust_terrain = false;
    data.end_mode = false;
    rebuild_pending = false;
    has_later_twin = false;
    in_octree = false;
}

PathEntry::PathEntry(PathEntry&& other) noexcept : PathEntry() {
    swap_path_entries(&other);
}

PathEntry& PathEntry::operator=(PathEntry&& other) noexcept {
    swap_path_entries(&other);
    return *this;
}

PathEntry::~PathEntry() {
    if (in_octree) {
        in_octree = false;
        if (game_object != nullptr) {
            game_object->remove_from_octree();
        }
    }
    for (auto const& object : owned_objects) {
        static_cast<engine::GameObject*>(object.get())->remove_from_octree();
    }
    owned_objects.clear();
}

void PathEntry::decrement_release_counts(std::vector<std::uint32_t>& release_counts) {
    auto const count = release_counts.size();
    for (auto& [cell, state] : release_cells) {
        if (!state.counted) {
            continue;
        }
        state.counted = false;
        auto const index = static_cast<std::uint64_t>(static_cast<std::int64_t>(cell.first));
        if (index >= count || release_counts[index] == 0) {
            continue;
        }
        --release_counts[index];
    }
}
}
