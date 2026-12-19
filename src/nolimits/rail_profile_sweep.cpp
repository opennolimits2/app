#include "nolimits/rail_profile_sweep.hpp"

#include "engine/allege.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/scalar_math.hpp"
#include "engine/value_noise.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/final_render.hpp"
#include "nolimits/profile_point.hpp"
#include "nolimits/rail_profile.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr auto FLATNESS_LIMIT = 0x1p-22f;

struct FaceScope {
    engine::StandardFace face;

    explicit FaceScope(engine::RefObject* material) {
        face.material = engine::IntrusivePointer<engine::RefObject>::retained(material);
    }
};

}

void RailSweepOutput::notify_observer(engine::Matrix4x3rm<float>& frame, bool at_start, bool at_end) {
    if (!observer) {
        return;
    }
    observer(frame, at_start, at_end);
}

void RailProfile::add_ring_faces(CreationMeshBuilder* builder, engine::RefObject* material, std::int32_t second_count, std::int32_t vertex_start) const {
    FaceScope scope(material);
    auto const vertex_count = static_cast<std::int32_t>(vertices.size());
    auto const add_edge_faces = [&](ProfileEdge const& edge, std::int32_t lower) {
        auto const upper = lower + vertex_count;
        scope.face.vertices = {upper + edge.first_vertex, lower + edge.first_vertex, lower + edge.second_vertex};
        builder->mesh->add_face(scope.face);
        scope.face.vertices = {upper + edge.first_vertex, lower + edge.second_vertex, upper + edge.second_vertex};
        builder->mesh->add_face(scope.face);
    };
    if (terrain_triangle_cache_size() > 0) {
        for (auto const& edge : edges) {
            for (std::int32_t ring = 0; ring < second_count; ++ring) {
                add_edge_faces(edge, vertex_start + ring * vertex_count);
            }
        }
        return;
    }
    for (std::int32_t ring = 0; ring < second_count; ++ring) {
        for (auto const& edge : edges) {
            add_edge_faces(edge, vertex_start + ring * vertex_count);
        }
    }
}

struct CapSetup {
    double distance;
    double offset;
    bool at_end;
};

void RailProfile::add_cap(CreationMeshBuilder* builder, engine::RefObject* material, Track const* track, bool local_space, RailSweepOutput* output,
                          float centroid_x, float centroid_y, CapSetup const& setup) {
    engine::Matrix4x3rm<float> frame;
    track->single_precision_frame_at_distance(TrackTrace::center, setup.distance, !local_space, frame);
    if (output != nullptr) {
        output->notify_observer(frame, !setup.at_end, setup.at_end);
    }
    builder->apply_track_sky_light(track, TrackTrace::center, setup.distance, nullptr);
    engine::Vector3<float> direction = {0, 0, 1};
    engine::Vector3<float> up = {0, -1, 0};
    auto flatness = 1.0F;
    if (setup.offset != 0.0) {
        engine::Matrix4x3rm<float> rotation;
        rotation.set_rotation_around_y(static_cast<float>(setup.offset));
        engine::Vector3<float> rotated;
        engine::transform_point_matrix4x3rm(rotation, direction, rotated);
        direction = rotated;
        engine::transform_point_matrix4x3rm(rotation, up, rotated);
        up = rotated;
        flatness = direction.z;
    }
    auto const base = builder->vertex_count();
    engine::Vector3<float> const facing = setup.at_end ? engine::Vector3<float>{-direction.x, -direction.y, -direction.z} : direction;
    auto const rotated_normal = frame.rotate_vector(facing);
    auto const rotated_up = frame.rotate_vector(up);
    engine::Vector3<float> binormal;
    engine::cross_dispatched(rotated_normal, rotated_up, binormal);
    auto* const top = builder->top_matrix();
    if (top != nullptr) {
        top->rotate_vector(rotated_normal);
        top->rotate_vector(rotated_up);
        top->rotate_vector(binormal);
    }
    builder->normal = rotated_normal;
    builder->tangent = rotated_up;
    builder->binormal = binormal;
    auto const flat = std::fabs(flatness);
    for (auto const& point : points) {
        engine::Vector3<float> position = {point.position.x, point.position.y, 0};
        if (!(flat < FLATNESS_LIMIT)) {
            auto const offset_x = position.x - centroid_x;
            auto const offset_y = position.y - centroid_y;
            auto const scaled_y = offset_y * direction.y;
            position.z = (-direction.x * offset_x - scaled_y) / direction.z;
        }
        engine::Vector3<float> world;
        engine::transform_point_matrix4x3rm(frame, position, world);
        builder->texture_coordinate = point.mapped_position;
        builder->add_vertex(world);
    }
    FaceScope scope(material);
    for (auto const& triangle : triangles) {
        scope.face.vertices = {triangle[setup.at_end ? 2 : 0] + base, triangle[1] + base, triangle[setup.at_end ? 0 : 2] + base};
        builder->mesh->add_face(scope.face);
    }
}

void RailProfile::sweep(CreationMeshBuilder* builder, engine::RefObject* material, std::int32_t first_count, std::int32_t second_count, Track const* track,
                        bool local_space, bool starts_with_cap, bool ends_with_cap, bool randomizes_texture_rows, RailSweepOutput* output, double track_length,
                        double length, double start_position, double end_position, double first_offset, double second_offset, double profile_length) {
    if (points.empty() || edges.empty()) {
        return;
    }
    ASSERT(vertices.size() < std::size_t(INT32_MAX));
    auto const vertex_count = vertices.size();
    if (vertex_count < 2) {
        return;
    }
    auto sum_x = 0.0F;
    auto sum_y = 0.0F;
    for (auto const& point : points) {
        sum_x = sum_x + point.position.x;
        sum_y = sum_y + point.position.y;
    }
    auto const point_count = static_cast<float>(points.size());
    auto minimum = points.front().position;
    auto maximum = minimum;
    for (auto point = points.begin() + 1; point != points.end(); ++point) {
        auto const& position = point->position;
        if (position.x < minimum.x) {
            minimum.x = position.x;
        }
        if (position.x > maximum.x) {
            maximum.x = position.x;
        }
        if (position.y < minimum.y) {
            minimum.y = position.y;
        }
        if (position.y > maximum.y) {
            maximum.y = position.y;
        }
    }
    auto const width = maximum.x - minimum.x == 0.0F ? std::fabs(maximum.y - minimum.y) : std::fabs(maximum.x - minimum.x);
    auto const centroid_x = sum_x / point_count;
    auto const previous_tangent_space = builder->has_tangent_space;
    builder->has_tangent_space = true;
    auto const centroid_y = sum_y / point_count;
    if (first_count >= 1) {
        std::int32_t segment_base = 0;
        std::int32_t texture_row = 0;
        std::int32_t previous_row = -1;
        auto const segment_length = length / static_cast<double>(engine::signed_divide(first_count, second_count));
        auto const texture_split = profile_length * 0.5;
        auto const second_count_float = static_cast<float>(second_count);
        auto const first_offset_float = static_cast<float>(first_offset);
        auto const second_offset_float = static_cast<float>(second_offset);
        auto const inverse_width = 1.0F / (width + width);
        do {
            auto const vertex_start = builder->vertex_count();
            if (second_count >= 0) {
                std::int32_t step = 0;
                while (true) {
                    auto const index = segment_base + step;
                    auto const distance = segment_boundary_position(index, first_count, track_length, length, start_position, end_position);
                    engine::Matrix4x3rm<float> frame;
                    track->single_precision_frame_at_distance(TrackTrace::center, distance, !local_space, frame);
                    if (output != nullptr) {
                        output->notify_observer(frame, index == 0, index == first_count);
                    }
                    builder->apply_track_sky_light(track, TrackTrace::center, distance, nullptr);
                    if (randomizes_texture_rows && step == 0) {
                        engine::Vector3<float> const first_position = {this->points.front().position.x, this->points.front().position.y, 0};
                        engine::Vector3<float> world;
                        engine::transform_point_matrix4x3rm(frame, first_position, world);
                        auto const noise = engine::value_noise_lattice(engine::round_to_integer(inverse_width * world.x),
                                                                      engine::round_to_integer(inverse_width * world.y),
                                                                      engine::round_to_integer(inverse_width * world.z));
                        auto const unit = noise * 0.5F + 0.5F;
                        auto const scaled = unit * 4.0F;
                        auto const floored = static_cast<std::int32_t>(std::floor(scaled));
                        auto const row = floored > 0 ? floored : 0;
                        auto const candidate = row & 3;
                        auto const next = (row + 1) & 3;
                        texture_row = candidate == previous_row ? next : candidate;
                        previous_row = texture_row;
                    }
                    float texture_v;
                    if (segment_length < texture_split) {
                        texture_v = static_cast<float>(segment_length * static_cast<double>(step) / profile_length);
                    } else {
                        texture_v = static_cast<float>(step) / second_count_float;
                    }
                    engine::Vector3<float> direction = {0, 0, 1};
                    auto rotation_angle = 0.0F;
                    auto rotates = false;
                    if (first_offset != 0.0 && index == 0) {
                        rotation_angle = first_offset_float;
                        rotates = true;
                    } else if (second_offset != 0.0 && index == first_count) {
                        rotation_angle = second_offset_float;
                        rotates = true;
                    }
                    if (rotates) {
                        engine::Matrix4x3rm<float> rotation;
                        rotation.set_rotation_around_y(rotation_angle);
                        engine::Vector3<float> rotated;
                        engine::transform_point_matrix4x3rm(rotation, direction, rotated);
                        direction = rotated;
                    }
                    auto const flatness = std::fabs(direction.z);
                    auto const half_texture_v = texture_v * 0.5F;
                    auto const upper_texture_v = half_texture_v + 0.5F;
                    for (auto const& vertex : vertices) {
                        engine::Vector3<float> position = {vertex.position.x, vertex.position.y, 0};
                        if (!(flatness < FLATNESS_LIMIT)) {
                            auto const offset_x = position.x - centroid_x;
                            auto const offset_y = position.y - centroid_y;
                            auto const scaled_y = offset_y * direction.y;
                            position.z = (-direction.x * offset_x - scaled_y) / direction.z;
                        }
                        auto texture_u = vertex.texture_coordinate;
                        float texture_row_v;
                        if (!randomizes_texture_rows) {
                            texture_row_v = texture_v;
                        } else if (texture_row == 3) {
                            texture_u = texture_u + 0.5F;
                            texture_row_v = upper_texture_v;
                        } else if (texture_row == 2) {
                            texture_row_v = upper_texture_v;
                        } else if (texture_row == 1) {
                            texture_u = texture_u + 0.5F;
                            texture_row_v = half_texture_v;
                        } else {
                            texture_row_v = half_texture_v;
                        }
                        engine::Vector3<float> world;
                        engine::transform_point_matrix4x3rm(frame, position, world);
                        auto const rotated_normal = frame.rotate_vector({vertex.normal.x, vertex.normal.y, 0});
                        engine::Vector3<float> const tangent = forward_winding ? engine::Vector3<float>{-vertex.normal.y, vertex.normal.x, 0}
                                                                               : engine::Vector3<float>{vertex.normal.y, -vertex.normal.x, 0};
                        auto const rotated_tangent = frame.rotate_vector(tangent);
                        engine::Vector3<float> binormal;
                        engine::cross_dispatched(rotated_normal, rotated_tangent, binormal);
                        if (forward_winding) {
                            binormal = {-binormal.x, -binormal.y, -binormal.z};
                        }
                        builder->normal = rotated_normal;
                        builder->tangent = rotated_tangent;
                        builder->binormal = binormal;
                        builder->texture_coordinate.x = texture_u;
                        builder->texture_coordinate.y = texture_row_v;
                        builder->add_vertex(world);
                    }
                    if (step == second_count) {
                        break;
                    }
                    ++step;
                }
            }
            add_ring_faces(builder, material, second_count, vertex_start);
            segment_base += second_count;
        } while (segment_base < first_count);
    }
    if (starts_with_cap && !points.empty() && !triangles.empty()) {
        add_cap(builder, material, track, local_space, output, centroid_x, centroid_y,
                {.distance = start_position, .offset = first_offset, .at_end = false});
    }
    if (ends_with_cap && !points.empty() && !triangles.empty()) {
        add_cap(builder, material, track, local_space, output, centroid_x, centroid_y,
                {.distance = end_position, .offset = second_offset, .at_end = true});
    }
    builder->has_tangent_space = previous_tangent_space;
}
}
