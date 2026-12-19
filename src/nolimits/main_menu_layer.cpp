#include "nolimits/main_menu_holder.hpp"

#include "engine/game_object.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/moving_mesh_object.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/scalar_math.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/spline.hpp"
#include "engine/stereo_view_setup.hpp"
#include "engine/system.hpp"
#include "engine/vector.hpp"
#include "nolimits/axis_angle.hpp"
#include "nolimits/interaction_object.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_menu_slot.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/menu_overlay.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_control.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
void MainMenuLayer::reset() {
    if (first_loaded) {
        first_reference->remove_from_scene();
        first_loaded = false;
    }
    first_shared.reset();
    first_reference.reset();
    if (second_loaded) {
        second_reference->remove_from_scene();
        second_loaded = false;
    }
    second_shared.reset();
    second_reference.reset();
    for (auto& slot : slots) {
        slot.reset();
    }
    input_active = false;
    active = false;
}

MainMenuLayer::~MainMenuLayer() {
    reset();
}

MainMenuLayer::MainMenuLayer(bool right_hand_flag, bool has_watch_flag) : right_hand(right_hand_flag), has_watch(has_watch_flag) {
    for (auto& bones : finger_bones) {
        bones.fill(-1);
    }
}

namespace {
constexpr float BOX_TOLERANCE = 4.0000004e-6f;

constexpr float HIGHLIGHT_SCALE = 0.2f;

constexpr float HIGHLIGHT_FLOOR = 0.5f;

constexpr std::int32_t HIGHLIGHT_HOVER_FRAMES = 100;

constexpr std::uint32_t PRESS_HOLD_MILLISECONDS = 400;

constexpr engine::Vector4<float> DEFAULT_FEEDBACK_COLOR = {.x = 0.9f, .y = 0.9f, .z = 1.0f, .w = 0.8f};
}

struct HoverFeedback {
    float first = 0;
    float second = 0;
    float third = 0;
    float strength = 0;
};

namespace {
engine::OrientedBoundingBox axis_box(engine::Vector3<float> const& center, engine::Vector3<float> const& half_extents) {
    return {
        .center = center,
        .half_extents = half_extents,
        .axes = {engine::Vector3<float>{.x = 1.0f}, engine::Vector3<float>{.y = 1.0f}, engine::Vector3<float>{.z = 1.0f}},
    };
}
}

void MainMenuLayer::hover_pressed(NLInteractionObject* candidate, HoverFeedback& feedback) {
    hover_state = HoverState::pressed;
    press_milliseconds = static_cast<std::uint32_t>(engine::System::milliseconds());
    press_feedback.x = feedback.first;
    press_feedback.y = feedback.second;
    press_feedback.z = HIGHLIGHT_FLOOR;
    if (candidate->enabled || candidate->process_action_events_when_disabled) {
        trigger_pointable_object(candidate);
        rumble_milliseconds = 0xdc;
        rumble_strength = 1.0f;
    }
    feedback.third = HIGHLIGHT_FLOOR;
}

void MainMenuLayer::hover_fading(NLInteractionObject* candidate, HoverFeedback& feedback) {
    auto const elapsed = static_cast<std::uint32_t>(engine::System::milliseconds()) - press_milliseconds;
    if (elapsed < PRESS_HOLD_MILLISECONDS) {
        feedback = {
            .first = press_feedback.x,
            .second = press_feedback.y,
            .third = press_feedback.z,
            .strength = 1.0f,
        };
        return;
    }
    auto const progress = static_cast<float>(elapsed - PRESS_HOLD_MILLISECONDS) / 500.0f;
    auto const fraction = engine::unit_clamped(progress);
    auto const enabled = candidate->enabled;
    auto const second_target = !enabled ? 0.5f : 1.0f;
    auto const first_target = !enabled ? 1.0f : 0.5f;
    auto const remaining = 1.0f - fraction;
    auto const half_fraction = fraction * 0.5f;
    feedback.strength = remaining + half_fraction;
    auto const first_kept = remaining * press_feedback.x;
    auto const second_kept = remaining * press_feedback.y;
    auto const third_kept = remaining * press_feedback.z;
    auto const first_added = fraction * first_target;
    auto const second_added = fraction * second_target;
    feedback.first = first_kept + first_added;
    feedback.second = second_kept + second_added;
    feedback.third = half_fraction + third_kept;
}

void MainMenuLayer::hover_sphere(NLInteractionObject* candidate, engine::Vector3<float> const* origin, HoverFeedback& feedback) {
    auto const hover_margin = std::fmax(candidate->hover_margin, 0.001f);
    auto const radius = candidate->radius;
    auto const inner_limit = hover_margin * 0.4f;
    auto const inner = radius < inner_limit ? inner_limit : radius;
    auto const reduced_radius = radius + -0.005f;
    auto const outer_limit = hover_margin * 0.2f;
    auto const lower = reduced_radius < outer_limit ? outer_limit : reduced_radius;
    auto const delta_x = candidate->transformation.rows[0][3] - origin->x;
    auto const delta_y = candidate->transformation.rows[1][3] - origin->y;
    auto const delta_z = candidate->transformation.rows[2][3] - origin->z;
    auto const squared_distance = delta_x * delta_x + delta_y * delta_y + delta_z * delta_z;
    auto const state = hover_state;
    if (state == HoverState::pressed) {
        if (!(squared_distance > inner * inner)) {
            hover_fading(candidate, feedback);
            return;
        }
        hover_state = HoverState::idle;
        return;
    }
    auto const outer = radius + hover_margin;
    if (state == HoverState::idle) {
        if (squared_distance < outer * outer) {
            hover_state = HoverState::hovering;
        }
        return;
    }
    if (state != HoverState::hovering) {
        return;
    }
    auto const enabled = candidate->enabled;
    feedback.first = !enabled ? 1.0f : 0.5f;
    feedback.second = !enabled ? 0.5f : 1.0f;
    rumble_strength = 0.0f;
    auto const distance = std::sqrt(squared_distance);
    feedback.strength = engine::unit_clamped(1.0f - (distance - inner) / (outer - inner));
    auto const highlighted = enabled || candidate->process_action_events_when_disabled;
    if (highlighted) {
        rumble_strength = (1.0f - feedback.strength) * 0.0f + feedback.strength * HIGHLIGHT_SCALE;
        rumble_milliseconds = HIGHLIGHT_HOVER_FRAMES;
    }
    if (distance < lower) {
        hover_pressed(candidate, feedback);
        return;
    }
    feedback.third = HIGHLIGHT_FLOOR;
    if (!(distance < inner) || !highlighted) {
        if (squared_distance >= outer) {
            hover_state = HoverState::idle;
        }
        return;
    }
    auto const blend = engine::unit_clamped((distance - lower) / (inner - lower));
    rumble_strength = (1.0f - blend) * HIGHLIGHT_FLOOR + blend * HIGHLIGHT_SCALE;
    rumble_milliseconds = HIGHLIGHT_HOVER_FRAMES;
}

void MainMenuLayer::hover_box(NLInteractionObject* candidate, engine::Vector3<float> const* origin, HoverFeedback& feedback) {
    auto const extents = candidate->extents;
    auto const& matrix = candidate->transformation;
    auto whole = axis_box({}, extents).transformed(matrix);
    auto const half_height = extents.y * 0.5f;
    auto upper = axis_box({.x = 0.0f, .y = extents.y, .z = 0.0f}, {.x = extents.x, .y = half_height, .z = extents.z}).transformed(matrix);
    auto lower = axis_box({.x = 0.0f, .y = -extents.y, .z = 0.0f}, {.x = extents.x, .y = half_height, .z = extents.z}).transformed(matrix);
    auto const upper_distance = upper.squared_distance_to(*origin);
    auto const lower_distance = lower.squared_distance_to(*origin);
    auto const whole_distance = whole.squared_distance_to(*origin);
    auto const state = hover_state;
    if (state == HoverState::pressed) {
        if (!(lower_distance > BOX_TOLERANCE)) {
            hover_fading(candidate, feedback);
            return;
        }
        hover_state = HoverState::idle;
        return;
    }
    if (state == HoverState::idle) {
        if (upper_distance <= BOX_TOLERANCE) {
            hover_state = HoverState::hovering;
        }
        return;
    }
    if (state != HoverState::hovering) {
        return;
    }
    auto const enabled = candidate->enabled;
    feedback.first = !enabled ? 1.0f : 0.5f;
    feedback.second = !enabled ? 0.5f : 1.0f;
    rumble_strength = 0.0f;
    auto const lower_center_distance = std::sqrt(lower_distance);
    auto const center_delta_x = lower.center.x - upper.center.x;
    auto const center_delta_y = lower.center.y - upper.center.y;
    auto const center_delta_z = lower.center.z - upper.center.z;
    auto const center_distance = std::sqrt(center_delta_x * center_delta_x + center_delta_y * center_delta_y + center_delta_z * center_delta_z);
    feedback.strength = engine::unit_clamped(1.0f - lower_center_distance / center_distance);
    if (enabled || candidate->process_action_events_when_disabled) {
        rumble_strength = (1.0f - feedback.strength) * 0.0f + feedback.strength * HIGHLIGHT_SCALE;
        rumble_milliseconds = HIGHLIGHT_HOVER_FRAMES;
    }
    if (!(lower_distance <= BOX_TOLERANCE)) {
        if (whole_distance > BOX_TOLERANCE) {
            hover_state = HoverState::idle;
        }
    }
    if (lower_distance <= BOX_TOLERANCE) {
        hover_pressed(candidate, feedback);
        return;
    }
    feedback.third = HIGHLIGHT_FLOOR;
}

void MainMenuLayer::store_hover_feedback(HoverFeedback const& feedback) {
    if (feedback.strength == highlight_intensity) {
        if (feedback.strength <= 0.0f) {
            return;
        }
        if (highlight_color.x == feedback.first && highlight_color.y == feedback.second && highlight_color.z == feedback.third) {
            return;
        }
    }
    highlight_intensity = feedback.strength;
    highlight_color.x = feedback.first;
    highlight_color.y = feedback.second;
    highlight_color.z = feedback.third;
    color_pending = false;
    auto* const instance = first_reference.get();
    if (instance == nullptr || !active) {
        return;
    }
    auto color = DEFAULT_FEEDBACK_COLOR;
    if (feedback.strength != 0.0f) {
        auto const clamped = engine::unit_clamped(feedback.strength);
        auto const first_part = clamped * feedback.first;
        auto const second_part = clamped * feedback.second;
        auto const remaining = 1.0f - clamped;
        auto const alpha_part = 0.8f * clamped;
        auto const tint = 0.9f * remaining;
        auto const third_part = clamped * feedback.third;
        auto const alpha_rest = remaining * 0.8f;
        color.x = first_part + tint;
        color.y = tint + second_part;
        color.z = remaining + third_part;
        color.w = alpha_part + alpha_rest;
    }
    instance->set_scene_object_entity_color(0, color);
}

void MainMenuLayer::update_pointer_hover(NLInteractionObject* candidate, engine::Vector3<float> const* origin) {
    if (hovered_object != candidate) {
        hover_state = HoverState::idle;
        hovered_object = candidate;
    }
    HoverFeedback feedback;
    if (candidate != nullptr) {
        if (candidate->type == InteractionObjectType::box) {
            hover_box(candidate, origin, feedback);
        } else if (candidate->type == InteractionObjectType::sphere) {
            hover_sphere(candidate, origin, feedback);
        }
    }
    store_hover_feedback(feedback);
}

namespace {
constexpr std::uint32_t hidden_render_flags = 0x200000;

constexpr std::size_t SLOT_COUNT = 11;

constexpr std::size_t LAST_SLOT = 10;

void approach(float& value, float target, float delta) {
    if (value < target) {
        value = delta * 16.0f + value;
        if (value > target) {
            value = target;
        }
        return;
    }
    if (value <= target) {
        return;
    }
    value = delta * -16.0f + value;
    if (value < target) {
        value = target;
    }
}
}

void MainMenuLayer::apply_hand_color() {
    auto* const instance = first_reference.get();
    if (instance == nullptr) {
        return;
    }
    if (!active) {
        return;
    }
    engine::Vector4<float> color = {.x = 0.9f, .y = 0.9f, .z = 1.0f, .w = 0.8f};
    auto const amount = highlight_intensity;
    if (amount != 0.0f) {
        auto const limited = std::fmin(amount, 1.0f);
        auto const t = amount > 0.0f ? limited : 0.0f;
        auto const scaled_x = highlight_color.x * t;
        auto const scaled_y = highlight_color.y * t;
        auto const inverse = 1.0f - t;
        auto const blue_scaled = 0.8f * t;
        auto const red_green = 0.9f * inverse;
        auto const product_z = t * highlight_color.z;
        auto const product_w = inverse * 0.8f;
        color.x = red_green + scaled_x;
        color.y = red_green + scaled_y;
        color.z = inverse + product_z;
        color.w = blue_scaled + product_w;
    }
    instance->set_scene_object_entity_color(0, color);
}

namespace {
void pose_finger(SceneObjectInstance* instance, std::array<std::int32_t, 3> const& bones, float x, float z) {
    for (auto const bone : bones) {
        if (bone == -1) {
            continue;
        }
        AxisAngle rotation;
        rotation.euler_rotation_to_axis_angle(x, 0.0f, z);
        instance->set_scene_object_bone_rotation(bone, rotation);
    }
}
}

void MainMenuLayer::pose_thumb(SceneObjectInstance* instance, float curl) {
    auto const inverse = 1.0f - curl;
    auto const quarter = inverse * 0.25f;
    auto const z = !right_hand ? -(inverse * 0.25f) : quarter;
    auto const base = -0.1f;
    constexpr std::array FACTORS = {0.5f, 0.6f, 0.7f};
    for (std::size_t index = 0; index != 3; ++index) {
        auto const bone = finger_bones[0][index];
        if (bone == -1) {
            continue;
        }
        auto const factor = FACTORS[index];
        auto const positive = inverse * factor + base;
        auto const negative = -(inverse * factor) - base;
        auto const y = !right_hand ? negative : positive;
        AxisAngle rotation;
        rotation.euler_rotation_to_axis_angle(0.0f, y, z);
        instance->set_scene_object_bone_rotation(bone, rotation);
    }
}

void MainMenuLayer::pose_index_finger(SceneObjectInstance* instance, float curl) {
    auto const x = curl * 1.04f - 0.24f;
    for (auto const bone : finger_bones[1]) {
        if (bone == -1) {
            continue;
        }
        AxisAngle rotation;
        rotation.euler_rotation_to_axis_angle(x, 0.0f, 0.0f);
        instance->set_scene_object_bone_rotation(bone, rotation);
    }
}

void MainMenuLayer::pose_middle_finger(SceneObjectInstance* instance, float curl) {
    auto const x = curl * 0.8f;
    auto const spread = curl * 0.15f;
    auto const z = !right_hand ? -(curl * 0.15f) : spread;
    pose_finger(instance, finger_bones[2], x, z);
}

void MainMenuLayer::pose_ring_finger(SceneObjectInstance* instance, float curl) {
    auto const x = curl * 0.8f;
    auto const spread = curl * 0.3f;
    auto const z = !right_hand ? -(curl * 0.3f) : spread;
    pose_finger(instance, finger_bones[3], x, z);
}

void MainMenuLayer::pose_little_finger(SceneObjectInstance* instance, float curl) {
    auto const x = curl * 0.8f;
    auto const spread = curl * 0.5f;
    auto const z = !right_hand ? -(curl * 0.5f) : spread;
    pose_finger(instance, finger_bones[4], x, z);
}

void MainMenuLayer::update_finger_tips() {
    update_pending_scene_object_instances(true, false);
    engine::process_deferred_updates();
    auto* const instance = first_reference.get();
    if (instance->has_moving_object == 0) {
        return;
    }
    auto* const object = static_cast<engine::MovingMeshObject*>(instance->game_object.get());
    if (object == nullptr) {
        return;
    }
    constexpr std::array DISTANCES = {2.9f, 2.6f, 2.6f, 2.3f, 2.0f};
    for (std::size_t finger = 0; finger != 5; ++finger) {
        auto const bone = finger_bones[finger][2];
        engine::Vector3<float> tip;
        auto const& bones = object->bone_matrices;
        auto const count = static_cast<std::uint64_t>(bones.size());
        if (bone >= 0 && count > static_cast<std::uint32_t>(bone)) {
            auto const distance = !right_hand ? DISTANCES[finger] : -DISTANCES[finger];
            engine::Vector3<float> const point = {.x = distance, .y = 0.0f, .z = 0.0f};
            engine::transform_point_matrix4x3rm_dispatched(bones[static_cast<std::uint32_t>(bone)].world, point, tip);
        }
        finger_tips[finger] = tip;
    }
    for (auto& tip : finger_tips) {
        engine::Vector3<float> world;
        engine::transform_point_matrix4x3rm_dispatched(object->local_frame, tip, world);
        tip = world;
    }
}

void MainMenuLayer::update_pointer_objects(float delta, engine::Matrix4x3rm<float> const* matrix) {
    auto selected = static_cast<std::uint32_t>(-1);
    auto none_selected = false;
    [&] {
        for (std::size_t index = 0; index != LAST_SLOT; ++index) {
            if (slots[index].pressed) {
                none_selected = false;
                selected = static_cast<std::uint32_t>(index);
                return;
            }
        }
        none_selected = !slots[LAST_SLOT].pressed;
        selected = slots[LAST_SLOT].pressed ? static_cast<std::uint32_t>(LAST_SLOT) : static_cast<std::uint32_t>(-1);
    }();
    std::array<std::int32_t, SLOT_COUNT> codes{};
    if (application_state() == ApplicationState::play) {
        auto* const views = play_views_instance();
        if (views != nullptr && (views->is_ride_view() || views->is_fly_by_view() || views->is_pursuit_view() || views->is_target_view())) {
            codes[4] = 4;
            codes[5] = 5;
            codes[8] = 7;
            codes[6] = 6;
        }
        codes[7] = 2;
        codes[9] = 3;
        codes[10] = 8;
    }
    for (std::size_t index = 0; index != SLOT_COUNT; ++index) {
        auto& slot = slots[index];
        auto* const object = slot.object.get();
        auto fade = 0.0f;
        std::int32_t code = 0;
        float extent = 0.006f;
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        switch (index) {
        case 0:
            code = 1;
            extent = 0.0125f;
            z = 0.0141982f;
            y = 0.06f;
            x = -0.006f;
            break;
        case 1:
            z = 0.0046533f;
            y = 0.06f;
            x = -0.013f;
            break;
        case 2:
            z = 0.0046533f;
            y = 0.06f;
            break;
        case 3:
            z = 0.0046533f;
            y = 0.06f;
            x = 0.013f;
            break;
        case 4:
            z = -0.0048916f;
            y = 0.06f;
            x = -0.013f;
            code = codes[4];
            break;
        case 5:
            z = -0.0048916f;
            y = 0.06f;
            code = codes[5];
            break;
        case 6:
            z = -0.0048916f;
            y = 0.06f;
            x = 0.013f;
            code = codes[6];
            break;
        case 7:
            z = -0.014337f;
            y = 0.06f;
            x = -0.013f;
            code = codes[7];
            break;
        case 8:
            z = -0.014337f;
            y = 0.06f;
            code = codes[8];
            break;
        case 9:
            z = -0.014337f;
            y = 0.06f;
            x = 0.013f;
            code = codes[9];
            break;
        case 10:
            z = 0.0141982f;
            y = 0.06f;
            x = 0.013f;
            code = codes[10];
            break;
        default:
            break;
        }
        slot.state_code = code;
        object->enabled = code != 0;
        object->active = code != 0;
        auto local = *matrix;
        local.translate_locally(x, y, z);
        object->set_transformation(&local);
        object->extents.x = extent;
        object->extents.y = 0.005f;
        object->extents.z = 0.004f;
        if (selected == index) {
            auto const progress = slot.range.x;
            auto const reversed = (progress + -0.5f) * -2.0f + 1.0f;
            auto const doubled = progress + progress;
            auto const argument = progress < 0.5f ? doubled : reversed;
            fade = engine::Spline::fade_cubic_with_clamp<float>(argument);
        }
        auto const texture_index = 1 <= code && code <= 8 ? code : 0;
        auto const element = slot.index;
        if (element == -1) {
            continue;
        }
        auto* const instance = second_reference.get();
        if (fade != slot.range.y) {
            slot.range.y = fade;
            engine::Vector3<float> const translation = {.x = 0.0f, .y = fade * -0.005f, .z = 0.0f};
            instance->set_scene_object_element_translation(element, translation);
        }
        if (texture_index != slot.texture_index) {
            slot.texture_index = texture_index;
            instance->set_scene_object_element_texture_animation_index(element, texture_index + 1);
        }
    }
    if (none_selected) {
        if (pointed_trigger_count == 0) {
            return;
        }
        for (std::size_t index = 0; index != SLOT_COUNT; ++index) {
            auto* const object = slots[index].object.get();
            if (!object->consume_action_event()) {
                continue;
            }
            auto& slot = slots[index];
            slot.range.x = 0.0f;
            slot.pressed = true;
            auto const state = slot.state_code;
            if (state == 0) {
                return;
            }
            if (pending_event != 0) {
                return;
            }
            auto const* const pressed_object = slot.object.get();
            auto const z = pressed_object->transformation.rows[2][3];
            auto const y = pressed_object->transformation.rows[1][3];
            auto const x = pressed_object->transformation.rows[0][3];
            pending_event = state;
            pending_event_vector.x = x;
            pending_event_vector.y = y;
            pending_event_vector.z = z;
            return;
        }
        return;
    }
    auto& slot = slots[static_cast<std::size_t>(static_cast<std::int32_t>(selected))];
    slot.range.x = delta * 3.0f + slot.range.x;
    if (slot.range.x < 1.0f) {
        return;
    }
    slot.pressed = false;
    slot.range.x = 0.0f;
}

bool MainMenuLayer::update(float delta, bool pointing_allowed, engine::StereoViewSetup const* setup) {
    auto thumb_state = false;
    auto hand_active = false;
    input_active = false;
    if (pointing_allowed) {
        using engine::VirtualRealityFrameFlag;
        auto const frame = setup->head_mounted_frame;
        auto const tracked = has_flag(frame, right_hand ? VirtualRealityFrameFlag::right_pose : VirtualRealityFrameFlag::left_pose);
        input_active = tracked;
        if (tracked) {
            auto const& pose = setup->head_mounted_poses[right_hand];
            first_button = has_flag(frame, !right_hand ? VirtualRealityFrameFlag::left_first_button : VirtualRealityFrameFlag::right_first_button);
            second_button = has_flag(frame, !right_hand ? VirtualRealityFrameFlag::left_second_button : VirtualRealityFrameFlag::right_second_button);
            trigger = pose.trigger;
            stick = pose.stick;
            auto const hand_matrix = setup->camera * pose.matrix;
            engine::Vector3<float> const point = {.x = !right_hand ? -0.047f : 0.047f, .y = -0.005f, .z = -0.068f};
            engine::transform_point_matrix4x3rm_dispatched(pose.matrix, point, hand_position);
            pointer_direction = {.x = -pose.matrix.rows[0][2], .y = -pose.matrix.rows[1][2], .z = -pose.matrix.rows[2][2]};
            pointer_right = {.x = pose.matrix.rows[0][0], .y = pose.matrix.rows[1][0], .z = pose.matrix.rows[2][0]};
            auto* const hand_instance = first_reference.get();
            if (hand_instance != nullptr && first_loaded) {
                auto matrix = hand_matrix;
                matrix.rotate_locally_around_y(3.1415927f);
                matrix.rotate_locally_around_x(-0.13962634f);
                matrix.rotate_locally_around_z(!right_hand ? -1.5707964f : 1.5707964f);
                matrix.translate_locally(0.0f, 0.0f, -0.047f);
                engine::Vector3<float> rotation;
                engine::Vector3<float> translation;
                engine::Vector3<float> scales;
                decompose_scene_object_matrix(matrix, rotation, translation, scales);
                hand_instance->set_script_translation(translation);
                hand_instance->set_script_rotation(rotation);
                std::array<float, 5> targets;
                if (!has_flag(frame, right_hand ? VirtualRealityFrameFlag::right_skeleton : VirtualRealityFrameFlag::left_skeleton)) {
                    resting = true;
                    targets = {1.0f, highlight_intensity > 0.0f ? 0.0f : 0.44f, 0.22f, 0.22f, 0.22f};
                } else {
                    resting = false;
                    targets = pose.finger_curls;
                }
                for (std::size_t index = 0; index != 5; ++index) {
                    approach(finger_curls[index], targets[index], delta);
                }
                thumb_state = finger_curls[1] < 0.3f;
                pose_thumb(hand_instance, finger_curls[0]);
                pose_index_finger(hand_instance, finger_curls[1]);
                pose_middle_finger(hand_instance, finger_curls[2]);
                pose_ring_finger(hand_instance, finger_curls[3]);
                pose_little_finger(hand_instance, finger_curls[4]);
                update_finger_tips();
                auto* const second_instance = second_reference.get();
                if (second_instance != nullptr && second_loaded) {
                    auto pointer_matrix = hand_matrix;
                    pointer_matrix.rotate_locally_around_y(!right_hand ? 1.5707964f : -1.5707964f);
                    pointer_matrix.rotate_locally_around_x(-1.5707964f);
                    pointer_matrix.translate_locally(!right_hand ? -0.135f : 0.135f, 0.015f, -0.035f);
                    auto const scale = 1.34f;
                    for (auto& row : pointer_matrix.rows) {
                        row[0] = row[0] * scale;
                        row[1] = row[1] * scale;
                        row[2] = row[2] * scale;
                    }
                    pointer_matrix.translate_locally(0.0f, 0.03f, 0.0f);
                    pointer_matrix.rotate_locally_around_x(0.47123894f);
                    pointer_matrix.rotate_locally_around_z(-0.10524336f);
                    pointer_matrix.translate_locally(0.0f, -0.03f, 0.0f);
                    decompose_scene_object_matrix(pointer_matrix, rotation, translation, scales);
                    second_instance->set_script_translation(translation);
                    second_instance->set_script_rotation(rotation);
                    second_instance->set_script_scale(scales);
                    if (has_watch) {
                        update_pointer_objects(delta, &pointer_matrix);
                    }
                }
                hand_active = true;
            }
        }
    }
    if (active != hand_active) {
        active = hand_active;
        color_pending = true;
        if (first_reference != nullptr) {
            std::uint32_t const render_flags = hand_active ? hidden_render_flags : 0;
            first_reference->set_render_flags(&render_flags);
        }
    }
    if (thumb_down != thumb_state) {
        hover_state = HoverState::idle;
        hovered_object = nullptr;
        thumb_down = thumb_state;
        color_pending = false;
        apply_hand_color();
    }
    if (color_pending) {
        color_pending = false;
        apply_hand_color();
    }
    return hand_active;
}

bool MainMenuLayer::hand_rays(engine::StereoViewSetup const* setup, engine::Vector3<float>* position,
                              engine::Vector3<float>* pointer_direction_out, engine::Vector3<float>* forward) const {
    if (!input_active) {
        return false;
    }
    engine::Vector3<float> transformed;
    engine::transform_point_matrix4x3rm_dispatched(setup->camera, hand_position, transformed);
    *position = transformed;
    *pointer_direction_out = engine::normalized(setup->camera.rotate_vector(pointer_direction));
    *forward = engine::normalized(setup->camera.rotate_vector(pointer_right));
    return true;
}
}
