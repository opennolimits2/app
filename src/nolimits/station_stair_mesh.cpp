#include "nolimits/final_render_station_building.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/final_render_station.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/station_gate_extents.hpp"
#include "nolimits/station_wall_graph.hpp"
#include "nolimits/terrain.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
using Frame = engine::Matrix4x3rm<float>;
using Vector = engine::Vector3<float>;

constexpr auto STEP_LENGTH = 0.26f;
constexpr auto TREAD_MARGIN = 0.03f;
constexpr auto CORNER_INSET = 0.05f;
constexpr auto GROUND_CLEARANCE = -0.3f;
constexpr Vector UP = {.x = 0, .y = 1, .z = 0};

Frame frame_from_axes(Vector const& right, Vector const& up_axis, Vector const& back, Vector const& origin) {
    return {.rows = {{{right.x, up_axis.x, back.x, origin.x}, {right.y, up_axis.y, back.y, origin.y}, {right.z, up_axis.z, back.z, origin.z}}}};
}

std::int32_t flat_vertex(CreationMeshBuilder* builder, Frame const& frame, Vector const& point, engine::Vector2<float> const& scale) {
    auto inverse = frame;
    inverse.invert_rigid();
    Vector local;
    engine::transform_point_matrix4x3rm_dispatched(inverse, point, local);
    builder->texture_coordinate = {.x = local.x * scale.x, .y = local.y * scale.y};
    return builder->add_vertex(point);
}

float ground_limit(Terrain const* terrain, Vector const& position) {
    Vector probe = {.x = position.x, .y = 0, .z = position.z};
    Vector normal;
    terrain->height_and_normal_at(probe, normal, false);
    return probe.y + GROUND_CLEARANCE;
}

void lower_to_ground(Vector& position, float limit) {
    auto const lowered = position.y + GROUND_CLEARANCE;
    position.y = lowered < limit ? lowered : limit;
}
}

std::int32_t CreationMeshBuilder::projected_vertex(engine::Matrix4x3rm<float> const& frame, engine::Vector3<float> const& face_normal,
                                                   engine::Vector3<float> const& point, engine::Vector2<float> const& scale) {
    auto inverse = frame;
    inverse.invert_rigid();
    auto rotation = frame;
    rotation.transpose_rotation();
    auto const rotated = rotation.rotate_vector(face_normal);
    Vector local;
    engine::transform_point_matrix4x3rm_dispatched(inverse, point, local);
    auto const absolute_x = std::fabs(rotated.x);
    auto const absolute_y = std::fabs(rotated.y);
    auto const absolute_z = std::fabs(rotated.z);
    float u;
    float v;
    if (absolute_x > absolute_y && absolute_x > absolute_z) {
        u = local.z * scale.x;
        v = local.y * scale.y;
    } else {
        u = local.x * scale.x;
        if (absolute_y > absolute_x && absolute_y > absolute_z) {
            v = local.z * scale.y;
        } else {
            v = local.y * scale.y;
        }
    }
    texture_coordinate.x = u;
    texture_coordinate.y = v;
    return add_vertex(point);
}

void build_wall_piece(Terrain* terrain, Vector const* origin, Vector const* start, Vector const* direction, CreationMeshBuilder* builder,
                      StationGateExtents* extents, WallGraph* graph, WallPieceIndices* result, float first_length, float width) {
    Vector crossed;
    engine::cross_dispatched(*direction, UP, crossed);
    auto const side = engine::normalized(crossed);
    Vector end;
    float adjusted_height;
    auto const count = station_stairs(terrain, *start, *direction, end, adjusted_height, STEP_LENGTH, width, 0.17f);
    auto const last = count - 1;
    if (last < 0) {
        return;
    }
    auto const forward = *direction;
    auto const negative_forward = negated(forward);
    auto const negative_side = negated(side);
    auto const negative_up = negated(UP);
    auto const half_width = width * 0.5f;
    auto const margin_width = half_width + TREAD_MARGIN;
    auto const frame = frame_from_axes(side, UP, negative_forward, *origin);
    auto const side_frame = frame_from_axes(negative_forward, UP, negative_side, *origin);
    auto const flat = [&](Frame const& projection, Vector const& point) {
        return flat_vertex(builder, projection, point, extents->first_scale);
    };
    auto const projected = [&](Vector const& normal, Vector const& point) {
        return builder->projected_vertex(frame, normal, point, extents->second_scale);
    };
    std::int32_t index = 0;
    for (;;) {
        auto const first_step = index == 0;
        auto const tread = first_step ? first_length : STEP_LENGTH;
        auto const base = first_step ? 0.0f : static_cast<float>(index - 1) * STEP_LENGTH + first_length;
        auto const extended = tread + TREAD_MARGIN;
        auto const near_start = forward * extended + *start;
        auto const margin_side = side * margin_width;
        auto const advance = forward * base;
        auto const index_value = static_cast<float>(index);
        auto const top_point = [&](Vector const& corner) {
            auto const sum = advance + corner;
            return Vector{.x = sum.x, .y = sum.y - index_value * adjusted_height, .z = sum.z};
        };
        std::array<Vector, 4> top = {
            top_point(near_start - margin_side),
            top_point(*start - margin_side),
            top_point(*start + margin_side),
            top_point(near_start + margin_side),
        };
        std::array<Vector, 4> underside = top;
        for (auto& corner : underside) {
            corner.y = corner.y + (-0.06f);
        }
        auto const inset_forward = forward * CORNER_INSET;
        auto const inset_side = side * CORNER_INSET;
        if (first_step) {
            result->indices[0] = graph->add_point(inset_side + (inset_forward + top[1]), true);
            result->indices[1] = graph->add_point((inset_forward + top[2]) - inset_side, true);
            result->indices[2] = graph->add_point((top[0] - inset_forward) + inset_side, true);
            result->indices[3] = graph->add_point((top[3] - inset_forward) - inset_side, true);
        }
        if (index == last) {
            result->indices[4] = graph->add_point((top[0] - inset_forward) + inset_side, true);
            result->indices[5] = graph->add_point((top[3] - inset_forward) - inset_side, true);
        }
        auto const next_index_value = static_cast<float>(index + 1);
        auto const negative_index_value = -index_value;
        auto const tread_end = forward * tread + *start;
        auto const half_side = side * half_width;
        auto const slab = UP * 0.06f;
        std::array<Vector, 4> raw = {
            advance + ((tread_end - half_side) - slab),
            advance + ((*start - half_side) - slab),
            advance + ((*start + half_side) - slab),
            advance + ((tread_end + half_side) - slab),
        };
        std::array<Vector, 4> lower = raw;
        for (auto& corner : lower) {
            corner.y = negative_index_value * adjusted_height + corner.y;
        }
        std::array<Vector, 2> next_lower = {raw[0], raw[3]};
        for (auto& corner : next_lower) {
            corner.y = corner.y - next_index_value * adjusted_height;
        }
        std::array<Vector, 4> ground = lower;
        auto const first_limit = ground_limit(terrain, ground[0]);
        lower_to_ground(ground[0], first_limit);
        auto const second_limit = ground_limit(terrain, ground[1]);
        lower_to_ground(ground[1], second_limit);
        auto const third_limit = ground_limit(terrain, ground[2]);
        lower_to_ground(ground[2], third_limit);
        auto const fourth_limit = ground_limit(terrain, ground[3]);
        lower_to_ground(ground[3], fourth_limit);
        if (index == last) {
            next_lower[0] = ground[0];
            next_lower[1] = ground[3];
        }
        builder->set_default_material(extents->first_material.get());
        if (first_step) {
            builder->normal = negative_forward;
            flat(frame, lower[1]);
            flat(frame, ground[1]);
            flat(frame, ground[2]);
            flat(frame, lower[2]);
            builder->add_quad_of_last_vertices(nullptr);
        }
        builder->normal = forward;
        flat(frame, lower[3]);
        flat(frame, next_lower[1]);
        flat(frame, next_lower[0]);
        flat(frame, lower[0]);
        builder->add_quad_of_last_vertices(nullptr);
        builder->normal = side;
        auto const side_first = flat(side_frame, lower[3]);
        auto const side_second = flat(side_frame, lower[2]);
        auto const side_third = flat(side_frame, ground[2]);
        auto const side_fourth = flat(side_frame, ground[3]);
        auto const side_fifth = flat(side_frame, next_lower[1]);
        builder->add_quad(side_first, side_second, side_third, side_fifth, nullptr);
        builder->add_face(side_fifth, side_third, side_fourth, nullptr);
        builder->normal = negative_side;
        auto const opposite_first = flat(side_frame, lower[1]);
        auto const opposite_second = flat(side_frame, lower[0]);
        auto const opposite_third = flat(side_frame, next_lower[0]);
        auto const opposite_fourth = flat(side_frame, ground[0]);
        auto const opposite_fifth = flat(side_frame, ground[1]);
        builder->add_quad(opposite_first, opposite_second, opposite_third, opposite_fifth, nullptr);
        builder->add_face(opposite_third, opposite_fourth, opposite_fifth, nullptr);
        builder->set_default_material(extents->second_material.get());
        builder->normal = UP;
        projected(UP, top[0]);
        projected(UP, top[1]);
        projected(UP, top[2]);
        projected(UP, top[3]);
        builder->add_quad_of_last_vertices(nullptr);
        builder->normal = forward;
        projected(forward, top[0]);
        projected(forward, top[3]);
        projected(forward, underside[3]);
        projected(forward, underside[0]);
        builder->add_quad_of_last_vertices(nullptr);
        builder->normal = negative_forward;
        projected(negative_forward, top[2]);
        projected(negative_forward, top[1]);
        projected(negative_forward, underside[1]);
        projected(negative_forward, underside[2]);
        builder->add_quad_of_last_vertices(nullptr);
        builder->normal = side;
        projected(side, top[3]);
        projected(side, top[2]);
        projected(side, underside[2]);
        projected(side, underside[3]);
        builder->add_quad_of_last_vertices(nullptr);
        builder->normal = negative_side;
        projected(negative_side, top[1]);
        projected(negative_side, top[0]);
        projected(negative_side, underside[0]);
        projected(negative_side, underside[1]);
        builder->add_quad_of_last_vertices(nullptr);
        builder->normal = negative_up;
        projected(negative_up, underside[0]);
        projected(negative_up, underside[3]);
        projected(negative_up, underside[2]);
        projected(negative_up, underside[1]);
        builder->add_quad_of_last_vertices(nullptr);
        ++index;
        if (index == count) {
            return;
        }
    }
}
}
