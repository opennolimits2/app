#include "nolimits/main_menu_pointer_state.hpp"
#include "nolimits/main_menu_holder.hpp"

#include "engine/color.hpp"
#include "engine/gui/gui.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/pool_block_budget.hpp"
#include "engine/render_submission.hpp"
#include "engine/scalar_math.hpp"
#include "engine/stereo_view_setup.hpp"
#include "engine/transparent_batch.hpp"
#include "engine/vector.hpp"
#include "nolimits/main_render_view.hpp"
#include "nolimits/ride.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <math.h>

namespace nolimits {
namespace {
struct MenuPointerVertex {
    engine::Vector3<float> position;
    std::uint32_t color = 0;
};

constexpr std::uint32_t RING_POINT_COUNT = 18;
constexpr std::uint32_t ELEMENT_BYTES = 0x40;
constexpr float BEAM_RADIUS = 0.003f;
constexpr float PATH_RADIUS = 0.015f;

using Ring = std::array<engine::Vector3<float>, RING_POINT_COUNT>;

engine::TransparentBatch* acquire_element_batch(engine::TransparentBatch* batch, engine::PoolBlockBudget* budget, engine::Shader const* shader) {
    if (batch != nullptr) {
        if (batch->used_bytes + ELEMENT_BYTES <= batch->capacity) {
            return batch;
        }
        engine::submit_pool_block(batch, budget);
    }
    auto* const fresh = budget->allocate_pool_block(ELEMENT_BYTES);
    fresh->shader = shader;
    fresh->flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::packed_color | engine::DynamicVertexFlag::sorted_by_state;
    fresh->vertex_stride = static_cast<std::uint32_t>(sizeof(MenuPointerVertex));
    fresh->item_count = 0;
    fresh->used_bytes = 0;
    return fresh;
}

float facing_ratio(engine::Vector3<float> const& eye, engine::Vector3<float> const& position, engine::Vector3<float> const& normal) {
    auto const view = engine::normalized(eye - position);
    auto const facing = engine::dot(view, normal);
    return facing > 0.0f ? std::fmin(facing, 1.0f) : 0.0f;
}

std::uint32_t beam_vertex_color(std::uint32_t base_color, engine::Vector3<float> const& eye, engine::Vector3<float> const& position,
                                engine::Vector3<float> const& normal) {
    engine::PackedColor color = {.channels = base_color};
    color.set_alpha_fraction(1.0f * powf(facing_ratio(eye, position, normal), 1.2f) + 0.0f);
    return color.channels;
}

std::uint32_t path_vertex_color(std::uint32_t base_color, engine::Vector3<float> const& eye, engine::Vector3<float> const& position,
                                engine::Vector3<float> const& normal) {
    engine::PackedColor color = {.channels = base_color};
    color.set_alpha_fraction(0.6f - powf(facing_ratio(eye, position, normal), 1.2f));
    return color.channels;
}

template <typename ColorFunction>
void append_ring_strip(engine::TransparentBatch*& batch, engine::PoolBlockBudget* budget, engine::Shader const* shader, std::uint32_t base_color,
                       engine::Vector3<float> const& eye, Ring const& first_positions, Ring const& first_normals, Ring const& second_positions,
                       Ring const& second_normals, ColorFunction color_function) {
    for (std::uint32_t index = 0; index < RING_POINT_COUNT; ++index) {
        auto const next = index == RING_POINT_COUNT - 1 ? 0 : index + 1;
        batch = acquire_element_batch(batch, budget, shader);
        auto* const vertices = batch->next_vertices<MenuPointerVertex>();
        vertices[0] = {.position = second_positions[next], .color = color_function(base_color, eye, second_positions[next], second_normals[next])};
        vertices[1] = {.position = first_positions[next], .color = color_function(base_color, eye, first_positions[next], first_normals[next])};
        vertices[2] = {.position = first_positions[index], .color = color_function(base_color, eye, first_positions[index], first_normals[index])};
        vertices[3] = {.position = second_positions[index], .color = color_function(base_color, eye, second_positions[index], second_normals[index])};
        batch->item_count = batch->item_count + 1;
        batch->used_bytes = batch->used_bytes + ELEMENT_BYTES;
    }
}
}

void build_menu_ring(std::array<engine::Vector3<float>, 18>* positions, std::array<engine::Vector3<float>, 18>* normals,
                     engine::Vector3<float> const* direction, std::uint64_t index, std::uint64_t count, engine::Vector3<float> const* points,
                     float radius) {
    engine::Vector3<float> tangent;
    if (count >= 2) {
        engine::Vector3<float> delta;
        if (index == 0) {
            delta = points[1] - points[0];
        } else {
            auto const& previous = points[index - 1];
            auto const& next = index + 1 != count ? points[index + 1] : points[index];
            delta = next - previous;
        }
        tangent = engine::normalized(delta);
    }
    engine::Vector3<float> side;
    engine::cross_dispatched(*direction, tangent, side);
    auto const unit_side = engine::normalized(side);
    auto const& origin = points[index];
    engine::Matrix4x3rm<float> frame;
    frame.rows[0] = {direction->x, tangent.x, unit_side.x, origin.x};
    frame.rows[1] = {direction->y, tangent.y, unit_side.y, origin.y};
    frame.rows[2] = {direction->z, tangent.z, unit_side.z, origin.z};
    for (std::uint32_t ring_index = 0; ring_index < RING_POINT_COUNT; ++ring_index) {
        auto const angle = static_cast<float>(ring_index) / 18.0f * engine::radians(360.0f);
        auto const sine = std::sin(angle);
        auto const cosine = std::cos(angle);
        engine::Vector3<float> const local = {.x = sine * radius, .y = 0.0f, .z = -cosine * radius};
        engine::Vector3<float> transformed;
        engine::transform_point_matrix4x3rm_dispatched(frame, local, transformed);
        (*positions)[ring_index] = transformed;
        (*normals)[ring_index] = engine::normalized(frame.rotate_vector(local));
    }
}

void MainMenuContent::render_head_mounted_menu(engine::StereoViewSetup const* setup) {
    auto const* const shader = static_cast<engine::Shader const*>(third_shared.get());
    if (shader == nullptr) {
        return;
    }
    auto* const budget = &pool_budget;
    budget->expected_bytes = budget->used_bytes;
    budget->used_bytes = 0;
    engine::TransparentBatch* batch = nullptr;
    auto const eye = setup->head_position;
    engine::Vector3<float> hit_point;
    engine::Vector3<float> origin;
    if (pointer_state.mouse.tracking != 0 && engine::gui::head_mounted_pointer(&hit_point, &origin)) {
        auto const& camera = setup->camera;
        engine::Vector3<float> start;
        engine::transform_point_matrix4x3rm_dispatched(camera, origin, start);
        engine::Vector3<float> end;
        engine::transform_point_matrix4x3rm_dispatched(camera, hit_point, end);
        auto const& hand = pointer_state.gestures.active_hand == ActiveHand::second ? second_layer : first_layer;
        auto const direction = camera.rotate_vector(hand.pointer_right);
        auto const delta = end - start;
        auto const length = engine::length(delta);
        auto const shortened = length + (-0.02f);
        if (!(length < 0x1p-22f) && shortened > 0.0f) {
            auto const inverse_length = 1.0f / length;
            auto const stop = start + delta * inverse_length * shortened;
            std::array<engine::Vector3<float>, 2> const points = {start, stop};
            Ring start_positions;
            Ring start_normals;
            Ring end_positions;
            Ring end_normals;
            build_menu_ring(&start_positions, &start_normals, &direction, 0, 2, points.data(), BEAM_RADIUS);
            build_menu_ring(&end_positions, &end_normals, &direction, 1, 2, points.data(), BEAM_RADIUS);
            engine::PackedColor base = {.channels = 0xc8f7945a};
            base.set_alpha(0xff);
            append_ring_strip(batch, budget, shader, base.channels, eye, start_positions, start_normals, end_positions, end_normals,
                              beam_vertex_color);
        }
    }
    if (!teleport_arc.points.empty()) {
        auto const point_count = static_cast<std::uint64_t>(teleport_arc.points.size());
        if (point_count >= 2) {
            auto const base_color = teleport_arc.marker_valid ? 0xfff7945a : 0xff285af7;
            Ring previous_positions;
            Ring previous_normals;
            build_menu_ring(&previous_positions, &previous_normals, &teleport_arc.direction, 0, point_count, teleport_arc.points.data(), PATH_RADIUS);
            for (std::uint64_t index = 1; index < point_count; ++index) {
                Ring current_positions;
                Ring current_normals;
                build_menu_ring(&current_positions, &current_normals, &teleport_arc.direction, index, point_count, teleport_arc.points.data(), PATH_RADIUS);
                append_ring_strip(batch, budget, shader, base_color, eye, previous_positions, previous_normals, current_positions,
                                  current_normals, path_vertex_color);
                previous_positions = current_positions;
                previous_normals = current_normals;
            }
        }
    }
    if (batch != nullptr) {
        engine::submit_pool_block(batch, budget);
    }
}

void render_head_mounted_menu(MainMenuHolder* menu, engine::StereoViewSetup const* setup) {
    menu->content->render_head_mounted_menu(setup);
}
}
