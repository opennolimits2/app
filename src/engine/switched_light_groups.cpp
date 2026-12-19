#include "engine/shadow_reset.hpp"

#include "engine/allege.hpp"
#include "engine/light.hpp"
#include "engine/light_group.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_target_attachment_bit.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_light_state.hpp"
#include "engine/scene_matrix_state.hpp"
#include "engine/texture.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
namespace {
RendererLight& light_state_at(std::vector<RendererLight>& lights, std::int32_t index) {
    if (lights.size() == static_cast<std::size_t>(index)) {
        lights.emplace_back();
        reset_light(lights[index]);
    }
    return lights[index];
}

void update_light_position(RendererLight& state, LightEntity const& light) {
    state.dirty_bits = LightDirtyBit{};
    Vector4<float> const direction = {.x = light.direction.x, .y = light.direction.y, .z = light.direction.z, .w = light.direction_w};
    auto const& previous = state.transformed_position;
    if (!has_flag(state.state_bits, LightStateBit::position) || previous.x != direction.x || previous.y != direction.y || previous.z != direction.z ||
        previous.w != direction.w) {
        state.state_bits |= LightStateBit::position;
        state.position = SceneMatrixState::instance().matrices.model_view * direction;
        state.transformed_position = direction;
        state.dirty_bits |= LightDirtyBit::position;
    }
}

void update_light_projection(RendererLight& state, LightEntity const& light) {
    Matrix4x4<float> product;
    multiply_matrix4x4_dispatched(light.shadow_texture_matrix, SceneMatrixState::instance().matrices.inverse_model_view, product);
    state.transformation = product;
    transpose_matrix4x4(state.transformation, state.transformation);
}

void assign_cookie_texture(RendererLight& state, LightEntity const& light) {
    state.texture = std::static_pointer_cast<Texture const>(light.cookie_texture);
}
}

void render_switched_light_groups(SwitchedLightEntry const* first_begin, SwitchedLightEntry const* first_end, SwitchedLightEntry const* second_begin,
                                  SwitchedLightEntry const* second_end, SwitchedLightEntry const* third_begin, SwitchedLightEntry const* third_end) {
    std::int32_t point_count = 0;
    std::int32_t shadow_count = 0;
    std::int32_t cookie_count = 0;
    std::int32_t shadow_cookie_count = 0;
    if (first_begin != first_end || second_begin != second_end || third_begin != third_end) {
        ASSERT(MatrixState::current() == &SceneMatrixState::instance().matrices);
        auto request = MatrixStateBit::model_view | MatrixStateBit::inverse_model_view;
        update_matrix_state(request);
        auto const& model_view = SceneMatrixState::instance().matrices.model_view;
        for (auto const* entry = first_begin; entry != first_end; ++entry) {
            auto const& light = *entry->light;
            if (light.type != LightType::point && light.type != LightType::spot) {
                continue;
            }
            auto& state = light_state_at(RendererLightState::instance().point_lights, point_count);
            update_light_position(state, light);
            if (light.type == LightType::spot) {
                state.update_spot(light, model_view);
            } else {
                update_point_light_parameters(state);
            }
            update_point_light_state(state, light, entry->fade);
            ++point_count;
        }
        for (auto const* entry = second_begin; entry != second_end; ++entry) {
            auto const& light = *entry->light;
            auto& lights = light.cookie_texture != nullptr ? RendererLightState::instance().spot_shadow_cookie_lights : RendererLightState::instance().spot_shadow_lights;
            auto& index = light.cookie_texture != nullptr ? shadow_cookie_count : shadow_count;
            auto& state = light_state_at(lights, index);
            update_light_position(state, light);
            state.update_spot(light, model_view);
            update_point_light_state(state, light, entry->fade);
            update_light_projection(state, light);
            state.texture_slot_index = light.shadow_slot;
            if (light.cookie_texture != nullptr) {
                assign_cookie_texture(state, light);
            }
            ++index;
        }
        for (auto const* entry = third_begin; entry != third_end; ++entry) {
            auto const& light = *entry->light;
            auto& state = light_state_at(RendererLightState::instance().spot_cookie_lights, cookie_count);
            update_light_position(state, light);
            state.update_spot(light, model_view);
            update_point_light_state(state, light, entry->fade);
            update_light_projection(state, light);
            state.texture_slot_index = -1;
            assign_cookie_texture(state, light);
            ++cookie_count;
        }
    }
    auto& counts = active_light_counts;
    counts[static_cast<std::size_t>(LightGroup::point)] = point_count;
    counts[static_cast<std::size_t>(LightGroup::spot_shadow)] = shadow_count;
    counts[static_cast<std::size_t>(LightGroup::spot_cookie)] = cookie_count;
    counts[static_cast<std::size_t>(LightGroup::spot_shadow_cookie)] = shadow_cookie_count;
    auto& flags = render_target_attachment_bits;
    auto const has_point = point_count > 0;
    auto const has_shadow = shadow_count > 0;
    auto const has_cookie = cookie_count != 0;
    auto const has_shadow_cookie = shadow_cookie_count > 0;
    auto const has_any = has_point || has_shadow || has_cookie || has_shadow_cookie;
    auto updated = flags & ~light_attachment_bits;
    updated = with_flag(updated, RenderTargetAttachmentBit::spot_shadow_cookie_light, has_shadow_cookie);
    updated = with_flag(updated, RenderTargetAttachmentBit::spot_cookie_light, has_cookie);
    updated = with_flag(updated, RenderTargetAttachmentBit::spot_shadow_light, has_shadow);
    updated = with_flag(updated, RenderTargetAttachmentBit::point_light, has_point);
    flags = with_flag(updated, RenderTargetAttachmentBit::any_light, has_any);
}
}
