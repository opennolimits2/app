#include "engine/object_angle_states.hpp"

#include "engine/allege.hpp"
#include "engine/engine.hpp"
#include "engine/game_object.hpp"
#include "engine/game_object_message.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_view.hpp"
#include "engine/scalar_math.hpp"

#include <cmath>
#include <cstdint>

namespace engine {

std::int8_t object_angle_index(GameObject const* object, ObjectAngleSettings const* settings, std::int32_t previous_index) {
    auto const& offset = camera_offset();
    auto const delta_x = object->bounding_box.center.x - offset.x;
    auto const delta_z = object->bounding_box.center.z - offset.z;
    if (settings->has_top_view) {
        auto const delta_y = object->bounding_box.center.y - offset.y;
        auto const square_x = delta_x * delta_x;
        auto const square_z = delta_z * delta_z;
        auto const elevation = std::fabs(std::atan2(delta_y, std::sqrt(square_x + square_z)));
        auto const top_index = truncated_to_int32(settings->view_count + -1.0f);
        if (top_index == previous_index) {
            auto const limit = settings->top_view_elevation + (-0.034906585f);
            if (elevation > limit && previous_index != -1) {
                return static_cast<std::int8_t>(previous_index);
            }
        } else {
            auto const limit = settings->top_view_elevation + 0.034906585f;
            if (elevation > limit && top_index != -1) {
                return static_cast<std::int8_t>(top_index);
            }
        }
    }
    auto const yaw = std::atan2(-delta_x, delta_z);
    EntityMessageGetObjectRotation message{GameObjectMessageType::object_rotation, 0.0f};
    auto const handled = const_cast<GameObject*>(object)->handle_message(&message);
    auto const rotation = handled ? message.rotation : -0.0f;
    auto const angle = yaw + rotation;
    auto const step = settings->step_fraction;
    if (previous_index != -1) {
        auto const degrees = truncated_to_int32(static_cast<float>(static_cast<double>(angle) * 57.29577951308232));
        auto const remainder = degrees % 360;
        auto const wrapped = remainder < 0 ? remainder + 360 : remainder;
        auto const tolerance = static_cast<std::uint32_t>(truncated_to_int32(step * 198.0f));
        if (previous_index == 0) {
            auto const upper = static_cast<std::int32_t>(360u - tolerance);
            auto const lower = static_cast<std::int32_t>(tolerance);
            if (!(wrapped >= lower && wrapped <= upper)) {
                return 0;
            }
        } else {
            auto const center = static_cast<std::uint32_t>(truncated_to_int32(step * static_cast<float>(previous_index * 360)));
            auto const lower = static_cast<std::int32_t>(center - tolerance);
            auto const upper = static_cast<std::int32_t>(center + tolerance);
            if (wrapped > lower && wrapped < upper) {
                return static_cast<std::int8_t>(previous_index);
            }
        }
    }
    auto const turns = angle / engine::radians(360.0f);
    auto const centered = static_cast<float>(static_cast<double>(step) * 0.5 + static_cast<double>(turns));
    auto const view_count = settings->has_top_view ? settings->view_count + -1.0f : settings->view_count;
    auto const count = truncated_to_int32(view_count);
    auto const fraction = centered - std::floor(centered);
    auto const scaled = fraction * static_cast<float>(count);
    auto const index = truncated_to_int32(std::floor(scaled));
    auto const last = static_cast<std::int32_t>(static_cast<std::uint32_t>(count) - 1u);
    auto const clamped = index < last ? index : last;
    return static_cast<std::int8_t>(index > 0 ? clamped : 0);
}

void object_fade_environment(GameObject const* object, Vector4<float>* value) {
    if (object == nullptr) {
        *value = {.x = 0, .y = 0, .z = 0.5f, .w = 0};
        return;
    }
    ObjectAngleState state;
    ObjectAngleSettings settings;
    auto const view_index = current_pass_key.packed();
    auto const frame = static_cast<std::uint32_t>(frame_number());
    if (!object->find_or_create_angle_state(view_index, &state, &settings)) {
        *value = {.x = 0, .y = 0, .z = 0.5f, .w = 0};
        return;
    }
    ASSERT(state.view_index == view_index);
    auto const restart = [&] {
        auto const index = object_angle_index(object, &settings, -1);
        state.current_index = index;
        state.previous_index = index;
        state.last_frame = frame;
        state.blend = 0.0f;
        object->store_angle_state(&state);
    };
    auto const current = state.current_index;
    if (current == -1) {
        restart();
    } else if (state.last_frame != frame) {
        if (state.last_frame != frame - 1) {
            restart();
        } else {
            auto const index = object_angle_index(object, &settings, current);
            if (state.current_index == index) {
                state.last_frame = frame;
            } else if (state.previous_index == index) {
                state.previous_index = state.current_index;
                state.current_index = index;
                state.blend = 1.0f - state.blend;
                state.last_frame = frame;
            } else {
                if (state.blend <= 0.5f) {
                    state.previous_index = state.current_index;
                }
                state.blend = 1.0f;
                state.current_index = index;
                state.last_frame = frame;
            }
            object->store_angle_state(&state);
        }
    }
    value->x = settings.step_fraction * static_cast<float>(state.current_index);
    value->y = settings.step_fraction * static_cast<float>(state.previous_index);
    value->z = state.blend;
    value->w = 0;
}

}
