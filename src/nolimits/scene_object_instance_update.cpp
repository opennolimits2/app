#include "nolimits/scene_object_instance_update.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/engine.hpp"
#include "engine/game_object.hpp"
#include "engine/light.hpp"
#include "engine/model.hpp"
#include "engine/moving_object.hpp"
#include "engine/node.hpp"
#include "engine/string_tools.hpp"
#include "engine/wildcard.hpp"
#include "nolimits/scene_object.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
namespace {
constexpr std::int32_t CUSTOM_PARAMETER_COUNT = 16;
constexpr std::int32_t SLOT_PARAMETER_COUNT = 4;
constexpr std::uint32_t USER_COLOR_COUNT = 16;
constexpr float CHANNEL_DIVISOR = 255.0f;

}

void apply_user_color_parameter(engine::GameObject* object, std::uint32_t slot, engine::Vector4<float> const* value) {
    ASSERT(slot < USER_COLOR_COUNT);
    object->set_custom_parameter(slot, *value);
    for (auto* child = object->first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        apply_user_color_parameter(child, slot, value);
    }
}

void SceneObjectInstance::apply_user_color(engine::GameObject* object, SceneObjectUserColor const& definition, std::uint32_t color) const {
    auto const slot = static_cast<std::uint32_t>(definition.slot);
    ASSERT(slot < USER_COLOR_COUNT);
    auto const& light_sources = definition.light_sources;
    if (!engine::is_blank(light_sources.c_str())) {
        auto const pattern = engine::trimmed(light_sources);
        auto* const model = instance_model();
        if (model != nullptr && !lights.empty()) {
            for (auto const* element = lights.data(); element != lights.data() + lights.size(); ++element) {
                auto* const light = element->light.get();
                auto* const node = model->node_at(element->node_index);
                auto* const node_light = node->light.get();
                if (node_light == nullptr) {
                    continue;
                }
                auto matched = false;
                {
                    auto const name = engine::trimmed(node->name);
                    matched = engine::wildcard_match(name.c_str(), pattern.c_str(), false);
                }
                if (matched) {
                    light->set_colors(color, 0xff000000u, node_light->color_scale);
                }
            }
        }
    }
    engine::Vector4<float> const value = {.x = static_cast<float>(color & 0xffu) / CHANNEL_DIVISOR,
                                        .y = static_cast<float>((color >> 8) & 0xffu) / CHANNEL_DIVISOR,
                                        .z = static_cast<float>((color >> 16) & 0xffu) / CHANNEL_DIVISOR,
                                        .w = static_cast<float>((color >> 24) & 0xffu) / CHANNEL_DIVISOR};
    apply_user_color_parameter(object, slot, &value);
}

void SceneObjectInstance::apply_user_colors() const {
    if (has_moving_object == 0 || game_object == nullptr) {
        return;
    }
    for (auto const& definition : scene_object->data.user_colors) {
        auto const slot = static_cast<std::uint32_t>(definition.slot);
        ASSERT(slot < USER_COLOR_COUNT);
        auto const color = user_colors_enabled[slot] == 0 ? definition.default_color.channels : user_colors[slot];
        apply_user_color(game_object.get(), definition, color);
    }
}

void SceneObjectInstance::apply_element_state(SceneObjectInstanceElementState& state, engine::MovingObject* object) const {
    if (state.visibility_changed) {
        state.visibility_changed = false;
        state.visible = render_flags != 0;
        object->set_hidden(render_flags == 0);
    }
    if (state.custom_parameter_mask != 0) {
        for (std::int32_t index = 0; index != CUSTOM_PARAMETER_COUNT; ++index) {
            if ((state.custom_parameter_mask & (1U << index)) != 0) {
                object->set_custom_parameter(static_cast<std::uint32_t>(index), state.custom_parameters[static_cast<std::size_t>(index)]);
            }
        }
        state.custom_parameter_mask = 0;
    }
    if (state.slot_parameters_changed) {
        for (std::int32_t index = 0; index != SLOT_PARAMETER_COUNT; ++index) {
            object->set_slot_parameter(static_cast<std::uint32_t>(index), state.slot_parameters[static_cast<std::size_t>(index)]);
        }
        state.slot_parameters_changed = false;
    }
    if (state.animation_frame_reset) {
        state.animation_frame_reset = false;
        object->set_animation_frame(0);
    }
    if (state.rotation_angle_changed) {
        state.rotation_angle_changed = false;
        object->set_rotation_angle(state.rotation_angle);
    }
}

}
