#include "nolimits/engine_owned_part.hpp"

#include "engine/color.hpp"
#include "engine/engine_creation_parameters.hpp"
#include "engine/inverse_square_root.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/pool_block_budget.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/render_submission.hpp"
#include "engine/scalar_math.hpp"
#include "engine/transparent_batch.hpp"
#include "engine/view_state.hpp"
#include "nolimits/engine_owned_instance.hpp"
#include "nolimits/main_render_view.hpp"
#include "nolimits/ride.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {

namespace {

using EngineOwnedVertex = engine::TransparentBatchVertex;

constexpr std::uint32_t QUAD_BYTES = 0x60;
constexpr float PUSH_TOWARD_CAMERA = -0.03f;

float lerp_by_fraction(engine::LinearCongruentialRandom48& random, float minimum, float maximum) {
    auto const fraction = static_cast<float>(random.next_fraction());
    return minimum * (1.0f - fraction) + maximum * fraction;
}

void initialize_slot(EngineOwnedPart& part, EngineOwnedParticleSlot& slot) {
    slot.last_age = 0.0f;
    std::int32_t frame = 0;
    if (part.frame_mode == ParticleFrameMode::random_of_4) {
        frame = 4 + (engine::random_integer(0, 3) << 2);
    } else if (part.frame_mode == ParticleFrameMode::random_of_16) {
        frame = 0x14 + (engine::random_integer(0, 0xf) << 2);
    }
    slot.frame = frame;
    auto rotation_speed = 0.0f;
    if (part.rotation_speed_minimum != 0.0f || part.rotation_speed_maximum != 0.0f) {
        rotation_speed = lerp_by_fraction(part.random, part.rotation_speed_minimum, part.rotation_speed_maximum) * engine::radians(360.0f);
    }
    slot.rotation_speed = rotation_speed;
    slot.size_x = lerp_by_fraction(part.random, part.size_x_minimum, part.size_x_maximum);
    slot.size_y = lerp_by_fraction(part.random, part.size_y_minimum, part.size_y_maximum);
    auto rotation = 0.0f;
    if (!part.velocity_aligned) {
        rotation = static_cast<float>(part.random.next_fraction()) * engine::radians(360.0f);
    }
    slot.rotation = rotation;
}

}

engine::Matrix4x3rm<float> EngineOwnedParticle::velocity_aligned_orientation(engine::Matrix4x3rm<float> const& orientation) const {
    engine::Vector3<float> const view_direction = {.x = orientation.rows[0][2], .y = orientation.rows[1][2], .z = orientation.rows[2][2]};
    engine::Vector3<float> side;
    engine::cross_dispatched(velocity, view_direction, side);
    auto const inverse_length = engine::fast_inverse_square_root(side.z * side.z + (side.x * side.x + side.y * side.y));
    auto const side_x = side.x * inverse_length;
    auto const side_y = side.y * inverse_length;
    auto const side_z = side.z * inverse_length;
    engine::Matrix4x3rm<float> result;
    result.rows = {{
        {side_x, velocity.x, view_direction.x, 0.0f},
        {side_y, velocity.y, view_direction.y, 0.0f},
        {side_z, velocity.z, view_direction.z, 0.0f},
    }};
    return result;
}

void render_engine_owned_part(EngineOwnedPart* part, EngineOwnedInstanceElement* element, void*, engine::ViewState* view_state,
                              engine::Matrix4x3rm<float> const* orientation) {
    auto* const shader = part->material->shader;
    if (shader == nullptr) {
        return;
    }
    auto& budget = part->budget;
    budget.expected_bytes = budget.used_bytes;
    auto const slot_index = static_cast<std::int64_t>(part->slot_index);
    budget.used_bytes = 0;
    engine::TransparentBatch* batch = nullptr;
    for (auto* particle = element->particle_list.next; particle != nullptr; particle = particle->next) {
        if (particle->group < part->first_group || particle->group >= part->last_group) {
            continue;
        }
        if (particle->age < 0.0f) {
            continue;
        }
        auto const position = particle->age * particle->inverse_lifetime;
        auto const alpha = part->alpha_curve.evaluate(position);
        if (!(alpha > 0.0f)) {
            continue;
        }
        std::int32_t alpha_byte = 0xff;
        if (alpha < 1.0f) {
            auto const scaled = alpha * 255.0f;
            auto const rounding = scaled < 0.0f ? -0.49999988f : 0.5f;
            alpha_byte = static_cast<std::int32_t>(scaled + rounding);
            if ((alpha_byte & 0xff) == 0) {
                continue;
            }
        }
        auto const size = part->size_curve.evaluate(position);
        auto const gradient_color = part->color_gradient.evaluate(position);
        engine::PackedColor color;
        color.set_from_linear_rgb(gradient_color);
        color.set_alpha(static_cast<std::uint8_t>(alpha_byte & 0xff));
        auto position_x = particle->position.x;
        auto position_y = particle->position.y;
        auto position_z = particle->position.z;
        auto& slot = particle->slots[static_cast<std::size_t>(slot_index)];
        auto& initialized = particle->slot_initialized[static_cast<std::size_t>(slot_index)];
        if (initialized == 0) {
            initialized = 1;
            initialize_slot(*part, slot);
        }
        if (particle->age > slot.last_age) {
            if (part->rotation_curve.keys.empty()) {
                auto const speed = part->rotation_speed_curve.keys.empty()
                                       ? slot.rotation_speed
                                       : part->rotation_speed_curve.evaluate(position);
                slot.rotation = (particle->age - slot.last_age) * speed + slot.rotation;
            }
            slot.last_age = particle->age;
        }
        auto const frame = static_cast<std::int64_t>(slot.frame);
        auto const size_x = slot.size_x;
        auto const size_y = slot.size_y;
        auto const packed_color = color.channels;
        engine::Matrix4x3rm<float> aligned;
        auto const* oriented = orientation;
        if (part->velocity_aligned) {
            aligned = particle->velocity_aligned_orientation(*orientation);
            oriented = &aligned;
        }
        auto const angle =
            part->rotation_curve.keys.empty() ? slot.rotation : part->rotation_curve.evaluate(position);
        auto const width_product = size.x * size_x;
        auto const half_width = width_product * 0.5f;
        auto const height_product = size.y * size_y;
        auto const half_height = height_product * 0.5f;
        auto const pivot_centered = part->pivot_x == 0.5f && part->pivot_y == 0.5f;
        engine::Matrix4x3rm<float> basis_storage;
        engine::Matrix4x3rm<float> const* basis = oriented;
        if (angle != 0.0f) {
            engine::Matrix4x3rm<float> rotation;
            rotation.set_rotation_around_z(-angle);
            if (!pivot_centered) {
                auto const shift_x = (half_width + half_width) * -(part->pivot_x + -0.5f);
                auto const shift_y = (half_height + half_height) * -(part->pivot_y + -0.5f);
                rotation.translate_locally(shift_x, shift_y, -0.0f);
            }
            basis_storage = *oriented * rotation;
            basis = &basis_storage;
            if (!pivot_centered) {
                position_x = position_x + basis->rows[0][3];
                position_y = position_y + basis->rows[1][3];
                position_z = position_z + basis->rows[2][3];
            }
        } else if (!pivot_centered) {
            auto const shift_x = (half_width + half_width) * (part->pivot_x + -0.5f);
            auto const shift_y = (half_height + half_height) * (part->pivot_y + -0.5f);
            basis_storage = *oriented;
            basis_storage.translate_locally(shift_x, shift_y, 0.0f);
            position_x = position_x + basis_storage.rows[0][3];
            position_y = position_y + basis_storage.rows[1][3];
            position_z = position_z + basis_storage.rows[2][3];
        }
        auto const column_x = engine::Vector3<float>{.x = basis->rows[0][0], .y = basis->rows[1][0], .z = basis->rows[2][0]};
        auto const column_y = engine::Vector3<float>{.x = basis->rows[0][1], .y = basis->rows[1][1], .z = basis->rows[2][1]};
        if (static_cast<std::int32_t>(slot_index) >= 1) {
            auto const& camera = view_state->camera_position;
            auto const delta_x = position_x - camera.x;
            auto const delta_y = position_y - camera.y;
            auto const delta_z = position_z - camera.z;
            auto const length = std::sqrt(delta_z * delta_z + (delta_x * delta_x + delta_y * delta_y));
            float direction_x = 0.0f;
            float direction_y = 0.0f;
            float direction_z = 0.0f;
            if (!(length < 0x1p-22f)) {
                auto const inverse_length = 1.0f / length;
                direction_x = delta_x * inverse_length;
                direction_y = delta_y * inverse_length;
                direction_z = delta_z * inverse_length;
            }
            auto const push_x = direction_x * PUSH_TOWARD_CAMERA;
            auto const push_y = direction_y * PUSH_TOWARD_CAMERA;
            auto const push_z = direction_z * PUSH_TOWARD_CAMERA;
            position_x = position_x + push_x;
            position_y = position_y + push_y;
            position_z = position_z + push_z;
        }
        if (batch == nullptr || batch->used_bytes + QUAD_BYTES > batch->capacity) {
            if (batch != nullptr) {
                engine::submit_pool_block(batch, &budget);
            }
            batch = budget.allocate_pool_block(QUAD_BYTES);
            batch->shader = shader;
            batch->flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::packed_color | engine::DynamicVertexFlag::first_texcoord_two;
            batch->vertex_stride = static_cast<std::uint32_t>(sizeof(engine::TransparentBatchVertex));
            batch->item_count = 0;
            batch->used_bytes = 0;
        }
        auto const axis_x_x = half_width * column_x.x;
        auto const axis_x_y = half_width * column_x.y;
        auto const axis_x_z = half_width * column_x.z;
        auto const axis_y_x = half_height * column_y.x;
        auto const axis_y_y = half_height * column_y.y;
        auto const axis_y_z = half_height * column_y.z;
        auto const sum_x = axis_y_x + axis_x_x;
        auto const sum_y = axis_y_y + axis_x_y;
        auto const sum_z = axis_y_z + axis_x_z;
        auto const difference_x = axis_x_x - axis_y_x;
        auto const difference_y = axis_x_y - axis_y_y;
        auto const difference_z = axis_x_z - axis_y_z;
        auto* const vertices = batch->next_vertices<EngineOwnedVertex>();
        auto const& coordinates = engine::SamplePatternTable::instance().quads[static_cast<std::size_t>(frame) / 4];
        vertices[0] = {.position = {.x = position_x - sum_x, .y = position_y - sum_y, .z = position_z - sum_z},
                       .color = packed_color,
                       .texture_coordinate = coordinates[0]};
        vertices[1] = {.position = {.x = difference_x + position_x, .y = difference_y + position_y, .z = difference_z + position_z},
                       .color = packed_color,
                       .texture_coordinate = coordinates[1]};
        vertices[2] = {.position = {.x = sum_x + position_x, .y = sum_y + position_y, .z = sum_z + position_z},
                       .color = packed_color,
                       .texture_coordinate = coordinates[2]};
        vertices[3] = {.position = {.x = position_x - difference_x, .y = position_y - difference_y, .z = position_z - difference_z},
                       .color = packed_color,
                       .texture_coordinate = coordinates[3]};
        batch->item_count = batch->item_count + 1;
        batch->used_bytes = batch->used_bytes + QUAD_BYTES;
    }
    if (batch != nullptr) {
        engine::submit_pool_block(batch, &budget);
    }
}

bool EngineOwnedParticle::update_engine_owned_particle(float seconds, EngineOwnedInstanceElement const* element) {
    auto const new_age = age + seconds;
    age = new_age;
    if (new_age >= lifetime) {
        auto* const particle_pool = pool;
        auto* const previous_link = previous;
        if (previous_link != nullptr) {
            previous_link->next = next;
        }
        auto* const next_link = next;
        if (next_link != nullptr) {
            next_link->previous = previous_link;
        }
        previous = particle_pool;
        next = particle_pool->next;
        auto* const pooled = particle_pool->next;
        if (pooled != nullptr) {
            pooled->previous = this;
        }
        particle_pool->next = this;
        return false;
    }
    if (!(new_age > 0.0f)) {
        return false;
    }
    auto const step = new_age > seconds ? seconds : new_age;
    auto const velocity_x = motion.x;
    auto const velocity_y = motion.y;
    auto const velocity_z = motion.z;
    auto const drag = element->drag;
    auto const damping_z = drag * velocity_z;
    auto const target_z = element->wind.z - damping_z;
    auto const change_z = step * target_z;
    auto const damping_x = velocity_x * drag;
    auto const damping_y = velocity_y * drag;
    auto const target_x = element->wind.x - damping_x;
    auto const target_y = element->wind.y - damping_y;
    auto const change_x = target_x * step;
    auto const change_y = target_y * step;
    auto const new_x = velocity_x + change_x;
    auto const new_y = velocity_y + change_y;
    auto const new_z = velocity_z + change_z;
    motion.x = new_x;
    motion.y = new_y;
    motion.z = new_z;
    if (element->normalize_direction) {
        velocity = motion;
        auto const direction_x = velocity.x;
        auto const direction_y = velocity.y;
        auto const partial = direction_x * direction_x + direction_y * direction_y;
        auto const direction_z = velocity.z;
        auto const inverse_length = engine::fast_inverse_square_root(direction_z * direction_z + partial);
        velocity.x = direction_x * inverse_length;
        velocity.y = direction_y * inverse_length;
        velocity.z = direction_z * inverse_length;
    }
    auto const speed = element->speed_curve.evaluate(new_age * inverse_lifetime);
    auto const distance = step * speed;
    auto const move_z = distance * new_z;
    auto const move_x = new_x * distance;
    auto const move_y = new_y * distance;
    position.x = move_x + position.x;
    position.y = move_y + position.y;
    position.z = move_z + position.z;
    return true;
}

void EngineOwnedParticle::add_scaled_point(engine::Vector3<float> const& point, float radius) {
    auto const scaled_x = point.x * radius;
    auto const scaled_y = point.y * radius;
    auto const scaled_z = radius * point.z;
    position.x = scaled_x + position.x;
    position.y = scaled_y + position.y;
    position.z = scaled_z + position.z;
}
}
