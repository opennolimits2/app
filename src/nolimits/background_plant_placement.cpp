#include "nolimits/background_plant_placement.hpp"

#include "engine/angle.hpp"
#include "engine/face_list.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/model.hpp"
#include "engine/nlvm/nlvm_native_math3d.hpp"
#include "engine/program_environment.hpp"
#include "engine/read_write_lock.hpp"
#include "engine/spin_lock.hpp"
#include "engine/standard_face.hpp"
#include "engine/scalar_math.hpp"
#include "engine/standard_mesh.hpp"
#include "nolimits/background_plant_layer.hpp"
#include "nolimits/background_plant_placer.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
engine::SpinLock& background_generation_lock() {
    static engine::SpinLock lock;
    return lock;
}

engine::ReadWriteLock& background_generation_output_lock() {
    static engine::ReadWriteLock lock;
    return lock;
}

namespace {
constexpr auto TRANSPARENT_ALPHA_MASK = 0xffu;

}

namespace {

void transform_vertex(engine::Matrix4x4<float> const& matrix, engine::Vertex& vertex) {
    engine::Vector3<float> transformed;
    engine::transform_point_matrix4x4_dispatched(matrix, vertex.position, transformed);
    vertex.position = transformed;
    engine::rotate_vector_matrix4x4_dispatched(matrix, vertex.normal, transformed);
    vertex.normal = transformed;
    auto const squared = transformed.x * transformed.x + transformed.y * transformed.y + transformed.z * transformed.z;
    auto const length = std::sqrt(squared);
    if (!(length < 0x1p-22f)) {
        auto const inverse = 1.0f / length;
        vertex.normal = {.x = transformed.x * inverse, .y = transformed.y * inverse, .z = transformed.z * inverse};
        return;
    }
    vertex.normal = {};
}

}

bool BackgroundPlantPlacement::overlaps(BackgroundPlantPlacement const& other) const {
    auto const reach = collision_radius + other.collision_radius;
    if (!(std::fabs(other.position.x - position.x) < reach)) {
        return false;
    }
    auto const delta_x = other.position.x - position.x;
    auto const delta_z = other.position.z - position.z;
    if (!(std::fabs(other.position.z - position.z) < reach)) {
        return false;
    }
    auto const squared_x = delta_x * delta_x;
    auto const squared_z = delta_z * delta_z;
    auto const squared_distance = squared_x + squared_z;
    auto const squared_reach = reach * reach;
    return squared_distance < squared_reach;
}

void BackgroundPlantPlacement::set_vertex(engine::Matrix4x4<float> const& matrix, engine::Vertex& vertex, engine::Vector3<float> corner_position,
                                          engine::Vector2<float> corner_coordinates) const {
    vertex.position = corner_position;
    vertex.normal = {.x = 0.0f, .y = 0.0f, .z = 1.0f};
    transform_vertex(matrix, vertex);
    vertex.texture_coordinates[0] = corner_coordinates;
    vertex.color = color.channels;
    vertex.texture_coordinates[1] = coordinates;
}

void BackgroundPlantPlacer::place(std::int32_t const& first, std::int32_t const& last) const {
    auto index = first;
    auto const end = last;
    if (index >= end) {
        return;
    }
    auto& spin_lock = background_generation_lock();
    auto& output_lock = background_generation_output_lock();
    auto const& ground = *generator;
    for (; index != end; ++index) {
        spin_lock.lock();
        auto const x_draw = next_clamped_unit(generator_state);
        auto const z_draw = next_clamped_unit(generator_state);
        spin_lock.unlock();
        auto const x = x_draw * limit_radius;
        auto const z = limit_radius * z_draw;
        auto const squared_z = z * z;
        auto const distance = std::sqrt(x * x + squared_z);
        if (distance >= limit_radius) {
            continue;
        }
        if (std::fabs(x) <= inner_radius && std::fabs(z) <= inner_radius) {
            continue;
        }
        auto const blend_radius = ground.blend_radius;
        auto const u = (x + blend_radius) * inverse_diameter;
        auto const v = (blend_radius - z) * inverse_diameter;
        auto const resolution = ground.ground_alpha_resolution;
        if (resolution != 0) {
            auto const resolution_value = static_cast<float>(resolution);
            auto const last_cell = resolution - 1;
            auto const column = engine::saturating_truncation(std::floor(u * resolution_value));
            auto const clamped_column = column > 0 ? (column < last_cell ? column : last_cell) : 0;
            auto const row = engine::saturating_truncation(std::floor(v * resolution_value));
            auto const clamped_row = row > 0 ? (row < last_cell ? row : last_cell) : 0;
            auto const alpha = static_cast<std::uint32_t>(ground.ground_alpha[clamped_row * resolution + clamped_column]);
            if (alpha == 0) {
                continue;
            }
            if (alpha != TRANSPARENT_ALPHA_MASK) {
                spin_lock.lock();
                auto const draw = generator_state->next_fraction();
                spin_lock.unlock();
                if (draw * 255.0f > static_cast<float>(alpha)) {
                    continue;
                }
            }
        }
        if (ground.ground_object == nullptr) {
            continue;
        }
        auto const ray_top = ground.base_heights[1] + 1.0f;
        auto const ray_length = ray_top - ground.base_heights[0];
        engine::Vector3<float> const origin = {.x = x, .y = ray_top, .z = z};
        engine::Vector3<float> const direction = {.x = 0.0f, .y = -1.0f, .z = 0.0f};
        engine::SceneQueryMode const trace_flags{};
        auto maximum_distance = ray_length;
        engine::Vector3<float> hit_position;
        engine::Plane<float> hit_plane;
        std::int32_t hit_index;
        if (!ground.ground_object->trace_ray_hit(&origin, &direction, &trace_flags, &maximum_distance,
                                                 &hit_position, &hit_plane, &hit_index)) {
            continue;
        }
        auto const hit_height = hit_position.y;
        if (!(hit_height >= 0.5f)) {
            continue;
        }
        spin_lock.lock();
        auto const selection = generator_state->next_fraction();
        spin_lock.unlock();
        std::int32_t selected = -1;
        for (std::int32_t layer_index = 0; layer_index < layer_count; ++layer_index) {
            auto const& layer = layers[layer_index];
            if (!(selection >= layer.range_begin)) {
                continue;
            }
            if (!(selection < layer.range_end)) {
                continue;
            }
            selected = layer_index;
            break;
        }
        if (selected < 0) {
            continue;
        }
        auto const& layer = layers[selected];
        BackgroundPlantPlacement candidate;
        candidate.position = {.x = x, .y = hit_height, .z = z};
        candidate.layer_index = selected;
        candidate.collision_radius = layer.slot.width * 0.55f;
        output_lock.lock_for_reading();
        auto const known_count = placements->size();
        auto overlapping = false;
        for (auto const& other : *placements) {
            if (candidate.overlaps(other)) {
                overlapping = true;
                break;
            }
        }
        output_lock.unlock_after_reading();
        if (overlapping) {
            continue;
        }
        candidate.height = layer.slot.height;
        candidate.sink = 0.0f;
        if (distance > fade_distances[0]) {
            auto const fade = (distance - fade_distances[0]) / (limit_radius - fade_distances[0]);
            spin_lock.lock();
            auto const draw = generator_state->next_fraction();
            spin_lock.unlock();
            if (1.0f - fade < draw) {
                continue;
            }
            auto const trunk_sink = layer.slot.trunk_sink;
            if (trunk_sink > 0.0f) {
                auto const sink = fade * trunk_sink;
                candidate.height = (1.0f - sink) * candidate.height;
                candidate.sink = sink;
            }
        }
        candidate.color.channels = 0xffffffffu;
        if (distance > fade_distances[1]) {
            auto const fade = (distance - fade_distances[1]) / (limit_radius - fade_distances[1]);
            candidate.color.set_alpha_fraction(1.0f - fade);
            if ((candidate.color.channels >> 24) == 0) {
                continue;
            }
        }
        candidate.half_width = layer.slot.width * 0.5f;
        candidate.coordinates = {.x = u, .y = v};
        candidate.allow_triangles = layer.slot.allow_triangles;
        candidate.allow_mirror = layer.slot.allow_mirror;
        candidate.billboard_distance_squared = billboard_distance_squared;
        output_lock.lock_for_writing();
        auto added_overlap = false;
        for (auto position = placements->begin() + static_cast<std::ptrdiff_t>(known_count); position != placements->end(); ++position) {
            if (candidate.overlaps(*position)) {
                added_overlap = true;
                break;
            }
        }
        if (!added_overlap) {
            placements->push_back(candidate);
        }
        output_lock.unlock_after_writing();
    }
}

void BackgroundPlantPlacement::add_background_plant(std::int32_t model_count, engine::Model* const* models, engine::RefObject* material) const {
    auto billboard = false;
    auto mirrored = false;
    if (allow_triangles) {
        auto const squared = position.x * position.x + position.y * position.y +
                             position.z * position.z;
        billboard = squared >= billboard_distance_squared;
    }
    if (allow_mirror) {
        mirrored = engine::random_fraction() > 0.5;
    }
    auto const angle = std::atan2(position.x, -position.z);
    engine::Matrix4x4<float> matrix = {.columns = {engine::Vector4<float>{.x = 1.0f, .y = 0.0f, .z = 0.0f, .w = 0.0f},
                                                 engine::Vector4<float>{.x = 0.0f, .y = 1.0f, .z = 0.0f, .w = 0.0f},
                                                 engine::Vector4<float>{.x = 0.0f, .y = 0.0f, .z = 1.0f, .w = 0.0f},
                                                 engine::Vector4<float>{.x = position.x, .y = position.y, .z = position.z, .w = 1.0f}}};
    matrix.rotate_locally_around_y(-angle);
    auto const wrapped = engine::wrap_radians(static_cast<double>(angle), false);
    auto const scaled = wrapped / 0x1.921fb6p2 * static_cast<double>(model_count);
    auto const floored = engine::saturating_truncation(std::floor(scaled));
    auto const last_model = model_count - 1;
    auto const limited = floored < last_model ? floored : last_model;
    auto* const model = models[floored > 0 ? limited : 0];
    auto created = engine::create_standard_mesh();
    auto* const mesh = created.get();
    auto const first_u = mirrored ? 1.0f : 0.0f;
    auto const second_u = mirrored ? 0.0f : 1.0f;
    if (billboard) {
        mesh->resize_vertices(3, false);
        mesh->resize_node_entries(1, false);
        mesh->clear_vertices();
        auto& vertices = mesh->vertices;
        set_vertex(matrix, vertices[0], {.x = 0.0f, .y = height, .z = 0.0f}, {.x = 0.5f, .y = 1.0f});
        set_vertex(matrix, vertices[1], {.x = -half_width, .y = 0.0f, .z = 0.0f}, {.x = first_u, .y = sink});
        set_vertex(matrix, vertices[2], {.x = half_width, .y = 0.0f, .z = 0.0f}, {.x = second_u, .y = sink});
        auto* const entry = mesh->node_container()->face(0);
        entry->material = engine::IntrusivePointer<engine::RefObject>::retained(material);
        entry->vertices = {0, 1, 2};
    } else {
        mesh->resize_vertices(4, false);
        mesh->resize_node_entries(2, false);
        mesh->clear_vertices();
        auto& vertices = mesh->vertices;
        set_vertex(matrix, vertices[0], {.x = -half_width, .y = height, .z = 0.0f}, {.x = first_u, .y = 1.0f});
        set_vertex(matrix, vertices[1], {.x = -half_width, .y = 0.0f, .z = 0.0f}, {.x = first_u, .y = sink});
        set_vertex(matrix, vertices[2], {.x = half_width, .y = 0.0f, .z = 0.0f}, {.x = second_u, .y = sink});
        set_vertex(matrix, vertices[3], {.x = half_width, .y = height, .z = 0.0f}, {.x = second_u, .y = 1.0f});
        auto* const first_entry = mesh->node_container()->face(0);
        first_entry->material = engine::IntrusivePointer<engine::RefObject>::retained(material);
        first_entry->vertices = {0, 1, 2};
        auto* const second_entry = mesh->node_container()->face(1);
        second_entry->material = engine::IntrusivePointer<engine::RefObject>::retained(material);
        second_entry->vertices = {0, 2, 3};
    }
    model->add_mesh(mesh);
    model->create_mesh_node(mesh);
}
}
