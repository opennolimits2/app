#include "nolimits/engine_owned_instance.hpp"

#include "engine/face_list.hpp"
#include "engine/graph_tools.hpp"
#include "engine/inverse_square_root.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix3x3.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/scalar_math.hpp"
#include "engine/standard_mesh.hpp"
#include "nolimits/engine_owned_part.hpp"
#include "nolimits/ride.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint32_t RETRY_LIMIT = 10;
constexpr float TRIANGLE_THIRD = 0.333333f;

}

namespace {

void spread_position_in_box(EngineOwnedInstanceElement* element, EngineOwnedParticle* particle) {
    if (element->extent_x > 0.0f) {
        auto const jitter = static_cast<float>(element->random.next_signed_fraction());
        particle->position.x = jitter * element->extent_x + particle->position.x;
    }
    if (element->extent_y > 0.0f) {
        auto const jitter = static_cast<float>(element->random.next_signed_fraction());
        particle->position.y = jitter * element->extent_y + particle->position.y;
    }
    if (element->extent_z > 0.0f) {
        auto const jitter = static_cast<float>(element->random.next_signed_fraction());
        particle->position.z = jitter * element->extent_z + particle->position.z;
    }
}

void spread_position_in_sphere(EngineOwnedInstanceElement* element, EngineOwnedParticle* particle) {
    auto const radius = element->extent_x;
    if (!(radius > 0.0f)) {
        return;
    }
    auto& random = element->random;
    auto const random_direction = [&random] {
        auto const azimuth = static_cast<float>(random.next_fraction()) * engine::radians(360.0f);
        auto const elevation = static_cast<float>(random.next_signed_fraction()) * engine::radians(90.0f);
        engine::Vector3<float> direction;
        engine::GraphTools::direction_from_angles(direction, elevation, azimuth);
        return direction;
    };
    if (std::bit_cast<std::array<std::uint8_t, 4>>(element->extent_y)[0] != 0) {
        particle->add_scaled_point(random_direction(), radius);
        return;
    }
    auto accepted = false;
    std::uint32_t attempts = 0;
    engine::Vector3<float> point;
    bool outside;
    do {
        point.x = static_cast<float>(random.next_signed_fraction());
        point.y = static_cast<float>(random.next_signed_fraction());
        point.z = static_cast<float>(random.next_signed_fraction());
        auto const length = std::sqrt(point.z * point.z + (point.x * point.x + point.y * point.y));
        outside = !(length <= 1.0f);
        accepted = accepted || !outside;
        attempts += outside ? 1 : 0;
    } while (outside && attempts < RETRY_LIMIT);
    if (!accepted) {
        auto const direction = random_direction();
        auto const scale = static_cast<float>(random.next_fraction());
        auto const scaled_x = direction.x * scale;
        auto const scaled_y = direction.y * scale;
        auto const scaled_z = direction.z * scale;
        point = {.x = scaled_x, .y = scaled_y, .z = scaled_z};
    }
    particle->add_scaled_point(point, radius);
}
}

EngineOwnedParticle* spawn_engine_owned_particle(EngineOwnedInstanceElement* element, std::uint32_t index) {
    auto* const particle = element->particle_pool->acquire_particle();
    if (particle == nullptr) {
        return nullptr;
    }
    auto* const list = &element->particle_list;
    auto* const previous = particle->previous;
    if (previous != nullptr) {
        previous->next = particle->next;
    }
    auto* const following = particle->next;
    if (following != nullptr) {
        following->previous = previous;
    }
    particle->previous = list;
    particle->next = nullptr;
    particle->next = list->next;
    if (list->next != nullptr) {
        list->next->previous = particle;
    }
    list->next = particle;
    particle->group = index;
    auto age = 0.0f;
    if (element->start_delay > 0.0f) {
        age = -static_cast<float>(element->random.next_fraction()) * element->start_delay;
    }
    particle->age = age;
    engine::Vector3<float> normal = {};
    auto* const owner = element->transform_owner;
    auto surface_oriented = false;
    if (owner == nullptr) {
        particle->position = element->position;
        if (element->shape == EngineOwnedEmissionShape::sphere) {
            spread_position_in_sphere(element, particle);
        } else if (element->shape == EngineOwnedEmissionShape::box) {
            spread_position_in_box(element, particle);
        }
    } else {
        auto* const mesh = owner->mesh;
        auto triangle_total = 0;
        if (mesh != nullptr) {
            triangle_total = static_cast<std::int32_t>(mesh->node_container()->triangle_count());
        }
        if (mesh == nullptr || triangle_total <= 0) {
            engine::Vector3<float> transformed;
            engine::transform_point_matrix4x3rm_dispatched(owner->transform, element->position, transformed);
            particle->position = transformed;
        } else {
            auto const triangle_index = engine::random_integer(0, triangle_total - 1);
            std::array<std::int32_t, 3> corners;
            mesh->node_container()->triangle(triangle_index, corners, nullptr);
            std::array<engine::Vector3<float>, 3> corner_positions;
            mesh->get_vertex_position(static_cast<std::uint32_t>(corners[0]), &corner_positions[0]);
            mesh->get_vertex_position(static_cast<std::uint32_t>(corners[1]), &corner_positions[1]);
            mesh->get_vertex_position(static_cast<std::uint32_t>(corners[2]), &corner_positions[2]);
            auto const height = (corner_positions[0].z + corner_positions[1].z + corner_positions[2].z) * TRIANGLE_THIRD;
            engine::Vector3<float> const center = {.x = (corner_positions[0].x + corner_positions[1].x + corner_positions[2].x) * TRIANGLE_THIRD,
                                                 .y = (corner_positions[0].y + corner_positions[1].y + corner_positions[2].y) * TRIANGLE_THIRD,
                                                 .z = height};
            engine::Vector3<float> transformed;
            engine::transform_point_matrix4x3rm_dispatched(owner->transform, center, transformed);
            particle->position = transformed;
            engine::triangle_normal(corner_positions[0], corner_positions[1], corner_positions[2], normal);
            surface_oriented = true;
        }
    }
    auto lifetime_base = element->lifetime_minimum;
    if (element->lifetime_minimum != element->lifetime_maximum) {
        auto const fraction = static_cast<float>(element->random.next_fraction());
        lifetime_base = element->lifetime_minimum * (1.0f - fraction) + element->lifetime_maximum * fraction;
    }
    auto const lifetime = std::fmax(lifetime_base + particle->age, 0.1f);
    particle->lifetime = lifetime;
    particle->inverse_lifetime = 1.0f / lifetime;
    if (element->velocity_from_angles) {
        auto const first_fraction = static_cast<float>(element->random.next_fraction());
        auto const azimuth = element->velocity_range[0] * (1.0f - first_fraction) + element->velocity_range[1] * first_fraction;
        auto const second_fraction = static_cast<float>(element->random.next_fraction());
        auto const elevation = element->velocity_range[2] * (1.0f - second_fraction) + element->velocity_range[3] * second_fraction;
        engine::Vector3<float> direction;
        engine::GraphTools::direction_from_angles(direction, elevation, azimuth);
        auto const speed = element->velocity_range[4];
        particle->motion = {.x = direction.x * speed, .y = direction.y * speed, .z = speed * direction.z};
    } else {
        auto const first_fraction = static_cast<float>(element->random.next_fraction());
        particle->motion.x = element->velocity_range[0] * (1.0f - first_fraction) + element->velocity_range[3] * first_fraction;
        auto const second_fraction = static_cast<float>(element->random.next_fraction());
        particle->motion.y = element->velocity_range[1] * (1.0f - second_fraction) + element->velocity_range[4] * second_fraction;
        auto const third_fraction = static_cast<float>(element->random.next_fraction());
        particle->motion.z = element->velocity_range[2] * (1.0f - third_fraction) + element->velocity_range[5] * third_fraction;
    }
    if (owner != nullptr && surface_oriented) {
        engine::Vector3<float> tangent;
        engine::perpendicular(normal, true, tangent);
        engine::Vector3<float> bitangent;
        engine::cross_dispatched(normal, tangent, bitangent);
        engine::Matrix3x3<float> const basis = {.columns = {tangent, bitangent, normal}};
        auto const rotated = basis * particle->motion;
        particle->motion = owner->transform.rotate_vector(rotated);
    }
    if (element->normalize_direction) {
        particle->velocity = particle->motion;
        auto const direction_x = particle->velocity.x;
        auto const direction_y = particle->velocity.y;
        auto const partial = direction_x * direction_x + direction_y * direction_y;
        auto const direction_z = particle->velocity.z;
        auto const inverse_length = engine::fast_inverse_square_root(direction_z * direction_z + partial);
        particle->velocity.x = direction_x * inverse_length;
        particle->velocity.y = direction_y * inverse_length;
        particle->velocity.z = direction_z * inverse_length;
    } else {
        particle->velocity = {.x = 0, .y = 1.0f, .z = 0};
    }
    return particle;
}
}
