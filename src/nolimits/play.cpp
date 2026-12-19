#include "nolimits/play.hpp"

#include "engine/abstract_input.hpp"
#include "engine/allege.hpp"
#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/engine_option.hpp"
#include "engine/exposure.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/frame_statistics.hpp"
#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/button_view.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_event_callback.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/label_view.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/gui/pop_up_menu.hpp"
#include "engine/gui/slider_view.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/gui/tab_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/ref_object.hpp"
#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"
#include "engine/time_service.hpp"
#include "engine/view_state.hpp"
#include "nolimits/bitmap_cache.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/control_panel13_state_switch_view.hpp"
#include "nolimits/control_panel_knob_view.hpp"
#include "nolimits/detect_nearest_coaster_runnable.hpp"
#include "nolimits/dynamic_day_sim.hpp"
#include "nolimits/editor_window_helpers.hpp"
#include "nolimits/external_ride_camera.hpp"
#include "nolimits/g_force_color.hpp"
#include "nolimits/image_bitmap_loader_assigner.hpp"
#include "nolimits/input_activity.hpp"
#include "nolimits/int_as_ref_object.hpp"
#include "nolimits/interaction_object.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_intern.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/new_setup_panel.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/play_command.hpp"
#include "nolimits/play_event.hpp"
#include "nolimits/play_fade_event.hpp"
#include "nolimits/play_frame.hpp"
#include "nolimits/play_ride_action_event.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/player_walk_view.hpp"
#include "nolimits/pointed_object.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/ride_control.hpp"
#include "nolimits/script_runner.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/settings_command.hpp"
#include "nolimits/settings_command_list.hpp"
#include "nolimits/telemetry_client.hpp"
#include "nolimits/telemetry_message.hpp"
#include "nolimits/time_statistics.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/units.hpp"
#include "nolimits/user_interface.hpp"
#include "nolimits/various_types.hpp"
#include "nolimits/virtual_reality_dialog.hpp"
#include "nolimits/weather.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr auto BODY_HEIGHT = 0.88f;
constexpr auto DEFAULT_EYE_HEIGHT = 0.71f;
}

engine::Vector3<float> PlayViews::walk_view_position() const {
    return {.x = walk_view.position.x, .y = walk_view.position.y + -BODY_HEIGHT, .z = walk_view.position.z};
}

void PlayViews::set_walk_view_position(engine::Vector3<float> const& position) {
    walk_view.position = {.x = position.x, .y = position.y + BODY_HEIGHT, .z = position.z};
    camera_tracked = false;
    camera_velocity = {};
    previous_camera_position = {};
    walk_view.velocity = {};
}

void eye_position_from_ground(engine::Vector3<float>& eye, bool custom_eye_height, float eye_height, engine::Vector3<float> const& ground) {
    eye = ground;
    if (custom_eye_height) {
        eye.y = (eye_height + BODY_HEIGHT) + eye.y;
        return;
    }
    eye.y = (eye.y + DEFAULT_EYE_HEIGHT) + BODY_HEIGHT;
}

void eye_position_from_body(engine::Vector3<float>& eye, bool custom_eye_height, float eye_height, engine::Vector3<float> const& body) {
    eye = body;
    eye.y = eye.y + (custom_eye_height ? eye_height : DEFAULT_EYE_HEIGHT);
}

Ride* Play::current_ride() const {
    auto const index = current_ride_index;
    if (index < 0 || static_cast<std::size_t>(index) >= rides.size()) {
        return nullptr;
    }
    return rides[static_cast<std::size_t>(index)].get();
}

bool Play::is_current_ride_train(NLTrain const* train) const {
    if (train == nullptr) {
        return false;
    }
    auto const* const ride = current_ride();
    if (ride == nullptr) {
        return false;
    }
    if (ride->coaster == nullptr) {
        return false;
    }
    return ride->train_index == train->index;
}

std::unique_ptr<Play>& Play::instance_owner() {
    static std::unique_ptr<Play> instance;
    return instance;
}

Play* Play::instance() {
    return instance_owner().get();
}

namespace {
using engine::gui::AddedMenuItem;
}

void Play::enable_item(AddedMenuItem const& added, bool enabled) {
    added.item->as_gui_object()->set_enabled(enabled);
}

void Play::open_virtual_reality_settings() {
    for (auto* scope = active_scope; scope != nullptr; scope = scope->next) {
        if (scope->type == PlayInputScopeType::settings) {
            return;
        }
    }
    PlayInputScope const scope{this, PlayInputScopeType::settings, nullptr, true};
    show_virtual_reality_settings();
}

namespace {
constexpr std::uint32_t CURSOR_COMMAND_INDEX = 15;
}

engine::gui::Window* Play::controller_mapping_window() {
    if (controller_mapping_panel != nullptr) {
        return controller_mapping_panel.get();
    }
    {
        engine::FilePath const path("base:data/gui/play/controllermapping.xml");
        controller_mapping_panel = engine::gui::load_window_file(path, nullptr, nullptr);
    }
    return controller_mapping_panel.get();
}

engine::gui::Window* Play::controller_mapping_overview_window() {
    if (controller_mapping_overview_panel != nullptr) {
        return controller_mapping_overview_panel.get();
    }
    {
        engine::FilePath const path("base:data/gui/play/controllermapping2.xml");
        controller_mapping_overview_panel = engine::gui::load_window_file(path, nullptr, nullptr);
    }
    return controller_mapping_overview_panel.get();
}

void Play::toggle_controller_mapping_window() {
    auto* const renderer = engine::Renderer::instance();
    if (renderer == nullptr) {
        return;
    }
    engine::gui::Window* window = nullptr;
    if (renderer->controller_input != nullptr) {
        window = controller_mapping_window();
    } else {
        return;
    }
    if (window == nullptr) {
        return;
    }
    if (window->shown && !window->fading_out) {
        window->hide();
        return;
    }
    build_controller_mapping_window();
    window->show();
    if (!head_mounted_mode() || (!controller_input_active && !head_mounted_pointer_active)) {
        cursor_shown = true;
    }
    engine::gui::set_focus_view(nullptr, engine::gui::FocusReason::pointer);
}

void Play::apply_controller_actions(PlayActionState const* actions) {
    auto const flags = actions->shared_action_bits;
    if (flags == actions->previous_shared_action_bits) {
        return;
    }
    if (has_flag(flags, SharedActionBit::action_menu) && !has_flag(actions->previous_shared_action_bits, SharedActionBit::action_menu)) {
        open_action_menu(ActionMenuSource::controller);
    }
    if (has_flag(actions->shared_action_bits, SharedActionBit::controller_mapping) &&
        !has_flag(actions->previous_shared_action_bits, SharedActionBit::controller_mapping)) {
        toggle_controller_mapping_window();
    }
    if (head_mounted_mode()) {
        return;
    }
    if (!has_flag(actions->shared_action_bits, SharedActionBit::cursor_toggle) || has_flag(actions->previous_shared_action_bits, SharedActionBit::cursor_toggle)) {
        return;
    }
    if (CURSOR_COMMAND_INDEX < command_states.size()) {
        command_states[CURSOR_COMMAND_INDEX].triggered = true;
    }
    auto const shown_before = cursor_shown;
    cursor_shown = shown_before ^ 1;
    cursor_requested = cursor_shown;
    if (shown_before != 0) {
        engine::gui::set_focus_view(nullptr, engine::gui::FocusReason::pointer);
    }
}

namespace {
constexpr auto LOOK_PIXELS_PER_SECOND = 650.0f;

constexpr std::uint16_t menu_action_menu_button = 0x80;

constexpr std::uint16_t menu_next_car_button = 0x200;

constexpr std::uint16_t menu_next_seat_button = 0x100;

constexpr std::uint16_t menu_next_train_button = 0x400;

constexpr std::uint16_t menu_next_ride_button = 0x2000;

constexpr std::uint16_t menu_nearest_station_button = 0x4000;

constexpr std::uint16_t menu_toggle_ride_view_button = 0x800;

constexpr std::uint16_t menu_cycle_view_mode_button = 0x1000;

constexpr std::uint16_t menu_action_buttons = 0x35;
}

void Play::release_command(std::vector<PlayCommandState>& states, PlayCommand command) {
    auto const index = static_cast<std::size_t>(command);
    if (index >= states.size()) {
        return;
    }
    states[index].held = false;
    states[index].value = 0;
}

void Play::mark_command_edge(std::vector<PlayCommandState>& states, PlayCommand command) {
    auto const index = static_cast<std::size_t>(command);
    if (index >= states.size()) {
        return;
    }
    states[index].triggered = true;
}

void Play::hold_command(std::vector<PlayCommandState>& states, PlayCommand command, float value, bool held, bool edge) {
    auto const index = static_cast<std::size_t>(command);
    if (index >= states.size()) {
        return;
    }
    auto& state = states[index];
    state.held = held;
    state.value = value;
    if (edge) {
        state.triggered = true;
    }
}

void Play::release_movement_inputs() {
    auto& movement = view_movement_input();
    if (stick_right_active) {
        stick_right_active = false;
        release_command(command_states, PlayCommand::fly_right);
        movement.x = 0.0f;
        stick_view_movement = false;
    }
    if (stick_left_active) {
        stick_left_active = false;
        release_command(command_states, PlayCommand::fly_left);
        movement.x = -0.0f;
        stick_view_movement = false;
    }
    if (stick_forward_active) {
        stick_forward_active = false;
        release_command(command_states, PlayCommand::fly_forward);
        movement.z = -0.0f;
        stick_view_movement = false;
    }
    if (stick_backward_active) {
        stick_backward_active = false;
        release_command(command_states, PlayCommand::fly_backward);
        movement.z = 0.0f;
        stick_view_movement = false;
    }
}

void Play::apply_movement_input(PlayActionState const* actions) {
    if (has_flag(actions->action_bits, PlayActionBit::movement_axes)) {
        apply_movement_axes(actions->axes.data());
        return;
    }
    if (!has_flag(actions->previous_action_bits, PlayActionBit::movement_axes)) {
        return;
    }
    release_movement_inputs();
}

void Play::update_turn_gesture(float seconds) {
    constexpr auto HALF = 0.5f;
    auto* const views = play_views_instance();
    if (views == nullptr) {
        return;
    }
    auto* const gesture = turn_gesture.get();
    auto const mode = gesture->turn_pending;
    if (mode == PlayTurnState::idle || mode == PlayTurnState::aiming_teleport) {
        return;
    }
    gesture->elapsed = gesture->elapsed + seconds;
    auto const elapsed = gesture->elapsed;
    auto const ramp = gesture->delay;
    auto const quotient = elapsed / ramp;
    auto const progress = !(elapsed >= ramp) ? quotient : 1.0f;
    auto const elapsed_over = elapsed >= gesture->duration;
    auto has_target = false;
    auto eased = false;
    auto blended = false;
    engine::Vector3<float> target;
    switch (mode) {
    case PlayTurnState::snap_turn:
        break;
    case PlayTurnState::eased_snap_turn:
        eased = true;
        break;
    case PlayTurnState::teleport:
        target = gesture->target_position;
        has_target = true;
        break;
    case PlayTurnState::eased_teleport:
        target = gesture->target_position;
        has_target = true;
        eased = true;
        blended = true;
        break;
    default:
        break;
    }
    auto const mark_finished_at_end = [&] {
        if (progress == 1.0f) {
            gesture->finished = true;
        }
    };
    auto const conclude = [&] {
        if (!elapsed_over) {
            return;
        }
        gesture->turn_pending = PlayTurnState::idle;
        if (has_target) {
            views->walk_view.play_platform_step_sound();
        }
    };
    if (mode != PlayTurnState::snap_turn && mode != PlayTurnState::eased_snap_turn && mode != PlayTurnState::teleport &&
        mode != PlayTurnState::eased_teleport) {
        auto const was_finished = gesture->finished;
        gesture->turn_pending = PlayTurnState::idle;
        if (was_finished) {
            return;
        }
        mark_finished_at_end();
        conclude();
        return;
    }
    auto const angle = gesture->angle;
    if (angle != 0.0f) {
        auto const yaw = !eased ? progress * angle + gesture->start_yaw : (progress > HALF ? angle : -0.0f) + gesture->start_yaw;
        views->set_walk_view_yaw(yaw);
    }
    if (gesture->finished) {
        conclude();
        return;
    }
    if (has_target) {
        auto const current = views->walk_view_position();
        engine::Vector3<float> position;
        if (blended) {
            position = progress > HALF ? target : current;
        } else {
            auto const remaining = 1.0f - progress;
            auto const kept_x = current.x * remaining;
            auto const kept_y = current.y * remaining;
            auto const kept_z = remaining * current.z;
            auto const added_x = target.x * progress;
            auto const added_y = target.y * progress;
            auto const added_z = progress * target.z;
            position = {.x = kept_x + added_x, .y = kept_y + added_y, .z = kept_z + added_z};
        }
        views->set_walk_view_position(position);
    }
    if (!eased) {
        mark_finished_at_end();
        conclude();
        return;
    }
    auto const distance = progress < HALF ? HALF - progress : progress + -HALF;
    auto const doubled = distance + distance;
    limit_frame_scalar(elapsed_over || progress == 1.0f ? 1.0f : doubled * doubled);
    mark_finished_at_end();
    conclude();
}

void Play::apply_controller_motion(float seconds, PlayActionState const* actions) {
    if (!input_enabled.movement) {
        release_movement_inputs();
        return;
    }
    if (cursor_shown) {
        return;
    }
    if (auto* const main = Main::instance(); main != nullptr && main->timedemo_statistics != nullptr) {
        return;
    }
    auto const bits = actions->action_bits;
    auto const previous = actions->previous_action_bits;
    auto& movement = view_movement_input();
    if (bits != previous) {
        auto const pressed = [&](PlayActionBit bit) { return has_flag(bits, bit) && !has_flag(previous, bit); };
        auto const released = [&](PlayActionBit bit) { return has_flag(previous, bit) && !has_flag(bits, bit); };
        if (pressed(PlayActionBit::next_car)) {
            mark_command_edge(command_states, PlayCommand::next_car);
            select_next_car();
        }
        if (pressed(PlayActionBit::next_train)) {
            mark_command_edge(command_states, PlayCommand::next_train);
            select_next_train();
        }
        if (pressed(PlayActionBit::next_seat)) {
            mark_command_edge(command_states, PlayCommand::next_seat);
            select_next_seat();
        }
        if (pressed(PlayActionBit::change_view_type)) {
            mark_command_edge(command_states, PlayCommand::change_view_type);
            toggle_ride_view();
        }
        if (pressed(PlayActionBit::change_view_mode)) {
            mark_command_edge(command_states, PlayCommand::change_view_mode);
            cycle_view_mode();
        }
        if (pressed(PlayActionBit::action)) {
            hold_command(command_states, PlayCommand::action, 1.0f, true, true);
            trigger_pointed_object_action();
        }
        if (pressed(PlayActionBit::fly_down)) {
            hold_command(command_states, PlayCommand::fly_down, 1.0f, true, true);
            movement.y = -1.0f;
            stick_view_movement = false;
        }
        if (pressed(PlayActionBit::fly_up)) {
            hold_command(command_states, PlayCommand::fly_up, 1.0f, true, true);
            movement.y = 1.0f;
            stick_view_movement = false;
        }
        if (released(PlayActionBit::action)) {
            release_command(command_states, PlayCommand::action);
        }
        if (released(PlayActionBit::fly_down)) {
            release_command(command_states, PlayCommand::fly_down);
            movement.y = -0.0f;
            stick_view_movement = false;
        }
        if (released(PlayActionBit::fly_up)) {
            release_command(command_states, PlayCommand::fly_up);
            movement.y = 0.0f;
            stick_view_movement = false;
        }
    }
    if (!turn_gesture->update(&actions->axes[4], 1) && has_flag(actions->action_bits, PlayActionBit::look_axes) && !play_views_instance()->ignore_input) {
        auto const scaled = seconds * LOOK_PIXELS_PER_SECOND;
        auto const horizontal = actions->axes[4] * scaled + controller_look_residual_x;
        controller_look_residual_x = horizontal;
        if (!head_mounted_mode()) {
            controller_look_residual_y = actions->axes[5] * scaled + controller_look_residual_y;
        }
        auto const whole_horizontal = static_cast<std::int32_t>(horizontal);
        auto yaw_pixels = 0.0f;
        std::int32_t whole_vertical = 0;
        if (whole_horizontal != 0) {
            yaw_pixels = static_cast<float>(whole_horizontal);
            controller_look_residual_x = horizontal - yaw_pixels;
            auto const vertical = controller_look_residual_y;
            whole_vertical = static_cast<std::int32_t>(vertical);
            if (whole_vertical != 0) {
                controller_look_residual_y = vertical - static_cast<float>(whole_vertical);
            }
        } else {
            auto const vertical = controller_look_residual_y;
            whole_vertical = static_cast<std::int32_t>(vertical);
            if (whole_vertical == 0) {
                apply_movement_input(actions);
                return;
            }
            controller_look_residual_y = vertical - static_cast<float>(whole_vertical);
        }
        auto const sensitivity = settings()->controller_sensitivity_factor();
        play_views_instance()->rotate(sensitivity * yaw_pixels, sensitivity * static_cast<float>(-whole_vertical));
    }
    apply_movement_input(actions);
}

void Play::apply_movement_axes(float const* axes) {
    if (play_views_instance()->ignore_input) {
        return;
    }
    auto& movement = view_movement_input();
    auto const horizontal = axes[0];
    if (horizontal >= 0.0f) {
        if (stick_left_active) {
            stick_left_active = false;
            release_command(command_states, PlayCommand::fly_left);
            movement.x = -0.0f;
            stick_view_movement = false;
        }
        auto const right = horizontal > 0.0f;
        if (right || stick_right_active) {
            auto const scaled = horizontal * 2.5f;
            hold_command(command_states, PlayCommand::fly_right, scaled, right, right);
            movement.x = scaled;
            stick_view_movement = true;
            stick_right_active = right;
        }
    } else {
        if (stick_right_active) {
            stick_right_active = false;
            release_command(command_states, PlayCommand::fly_right);
            movement.x = 0.0f;
            stick_view_movement = false;
        }
        auto const left = horizontal < 0.0f;
        if (left || stick_left_active) {
            auto const scaled = horizontal * -2.5f;
            hold_command(command_states, PlayCommand::fly_left, scaled, left, left);
            movement.x = -scaled;
            stick_view_movement = true;
            stick_left_active = left;
        }
    }
    auto const vertical = axes[1];
    if (vertical >= 0.0f) {
        if (stick_backward_active) {
            stick_backward_active = false;
            release_command(command_states, PlayCommand::fly_backward);
            movement.z = 0.0f;
            stick_view_movement = false;
        }
        auto const forward = vertical > 0.0f;
        if (forward || stick_forward_active) {
            auto const scaled = vertical * 3.0f;
            hold_command(command_states, PlayCommand::fly_forward, scaled, forward, forward);
            movement.z = -scaled;
            stick_view_movement = true;
            stick_forward_active = forward;
        }
    } else {
        if (stick_forward_active) {
            stick_forward_active = false;
            release_command(command_states, PlayCommand::fly_forward);
            movement.z = -0.0f;
            stick_view_movement = false;
        }
        auto const backward = vertical < 0.0f;
        if (backward || stick_backward_active) {
            auto const scaled = vertical * -3.0f;
            hold_command(command_states, PlayCommand::fly_backward, scaled, backward, backward);
            movement.z = scaled;
            stick_view_movement = true;
            stick_backward_active = backward;
        }
    }
}

void Play::apply_menu_movement(MainMenuControllerInput const* input) {
    if (has_pointer_flag(input->pointer_flags, PointerFlag::first_stick)) {
        apply_movement_axes(&input->first_stick.x);
        return;
    }
    if (!has_pointer_flag(input->previous_pointer_flags, PointerFlag::first_stick)) {
        return;
    }
    release_movement_inputs();
}

void Play::apply_head_mounted_menu_input(MainMenuControllerInput const* input, float seconds) {
    if (!input_enabled.movement) {
        release_movement_inputs();
        if (!input_enabled.action_menu) {
            return;
        }
        if ((input->flags & menu_action_menu_button) == 0) {
            return;
        }
        open_action_menu(ActionMenuSource::controller);
        return;
    }
    auto const cursor_visible = cursor_shown;
    if (input->flags != 0) {
        if ((input->flags & menu_action_menu_button) != 0) {
            open_action_menu(ActionMenuSource::controller);
        }
        if ((input->flags & menu_next_car_button) != 0) {
            select_next_car();
        }
        if ((input->flags & menu_next_seat_button) != 0) {
            select_next_seat();
        }
        if ((input->flags & menu_next_train_button) != 0) {
            select_next_train();
        }
        if ((input->flags & menu_next_ride_button) != 0) {
            select_next_ride();
        }
        if ((input->flags & menu_nearest_station_button) != 0) {
            select_nearest_station();
        }
        if ((input->flags & menu_toggle_ride_view_button) != 0) {
            toggle_ride_view();
        }
        if ((input->flags & menu_cycle_view_mode_button) != 0) {
            cycle_view_mode();
        }
    }
    if (cursor_visible) {
        return;
    }
    if ((input->flags & menu_action_buttons) != 0) {
        hold_command(command_states, PlayCommand::action, 1.0f, true, true);
        trigger_pointed_object_action();
    }
    if ((input->released & menu_action_buttons) != 0) {
        release_command(command_states, PlayCommand::action);
    }
    auto const head_mounted = head_mounted_mode();
    auto plain = true;
    if (head_mounted) {
        auto const comfort_teleport = settings()->vr_comfort8;
        plain = comfort_teleport == 0;
        if (settings()->vr_comfort7 != 0) {
            turn_gesture->update(&input->second_stick.x, 1);
            if (comfort_teleport != 0) {
                turn_gesture->update(&input->first_stick.x, 0);
                turn_gesture->update_teleport(&input->first_stick.x, 0);
                turn_gesture->update_teleport(&input->second_stick.x, 1);
                return;
            }
            apply_menu_movement(input);
            return;
        }
    }
    if (has_pointer_flag(input->pointer_flags, PointerFlag::second_stick) && !play_views_instance()->ignore_input) {
        auto const scaled = seconds * LOOK_PIXELS_PER_SECOND;
        auto const horizontal = input->second_stick.x * scaled + controller_look_residual_x;
        controller_look_residual_x = horizontal;
        if (!head_mounted) {
            controller_look_residual_y = input->second_stick.y * scaled + controller_look_residual_y;
        }
        auto const whole_horizontal = static_cast<std::int32_t>(horizontal);
        auto yaw_pixels = 0.0f;
        std::int32_t whole_vertical = 0;
        auto rotated = true;
        if (whole_horizontal != 0) {
            yaw_pixels = static_cast<float>(whole_horizontal);
            controller_look_residual_x = horizontal - yaw_pixels;
            auto const vertical = controller_look_residual_y;
            whole_vertical = static_cast<std::int32_t>(vertical);
            if (whole_vertical != 0) {
                controller_look_residual_y = vertical - static_cast<float>(whole_vertical);
            }
        } else {
            auto const vertical = controller_look_residual_y;
            whole_vertical = static_cast<std::int32_t>(vertical);
            rotated = whole_vertical != 0;
            if (rotated) {
                controller_look_residual_y = vertical - static_cast<float>(whole_vertical);
            }
        }
        if (rotated) {
            auto const sensitivity = settings()->controller_sensitivity_factor();
            play_views_instance()->rotate(sensitivity * yaw_pixels, sensitivity * static_cast<float>(-whole_vertical));
        }
    }
    if (plain) {
        apply_menu_movement(input);
        return;
    }
    turn_gesture->update_teleport(&input->first_stick.x, 0);
    turn_gesture->update_teleport(&input->second_stick.x, 1);
}

namespace {
constexpr std::int32_t FIRST_VIEW_TRANSITION = 3;

constexpr std::uint8_t INITIAL_RIDE_HINT_COUNTDOWN = 3;
}

void Play::update_cursor_state() {
    if (help_window_visible()) {
        return;
    }
    if (window_is_visible(simulation_panel.get()) || window_is_visible(ride_control_panel.get()) ||
        window_is_visible(NewSetupPanel::instance_owner().get()) || window_is_visible(ride_list_panel.get()) ||
        window_is_visible(weather_panel.get()) || window_is_visible(view_panel.get()) || window_is_visible(controller_mapping_panel.get()) ||
        window_is_visible(controller_mapping_overview_panel.get()) || window_is_visible(quick_help_window.get()) || window_is_visible(debug_panel.get()) ||
        window_is_visible(developer_panel.get())) {
        return;
    }
    if (status_window_visible()) {
        return;
    }
    cursor_shown = false;
}

void Play::update_free_view(PlayViews* views) {
    engine::Vector3<float> eye;
    eye_position_from_body(eye, false, 0, views->walk_view.position);
    auto const nearest = find_nearest_script_camera(&eye);
    if (nearest.get() == nearest_script_camera.get()) {
        return;
    }
    auto* const camera = static_cast<ExternalRideCamera*>(nearest.get());
    auto enter = false;
    if (camera == nullptr) {
        if (!attraction_mode() && script_camera_hint_message != 0) {
            dismiss_main_message(MainCommandQueue::instance(), script_camera_hint_message);
            script_camera_hint_message = 0;
        }
    } else if (camera->enter_warp_point_auto_activate) {
        enter = true;
    } else if (!attraction_mode() && !(head_mounted_mode() && head_mounted_pointer_active)) {
        auto* const queue = MainCommandQueue::instance();
        auto const* const title = camera->label.empty() ? "Script Camera" : camera->label.c_str();
        if (controller_input_active) {
            auto const glyph = action_glyph(input_activity(), ControllerAction::change_view_type, true);
            if (glyph.path.text.empty() || !engine::File::path_exists(glyph.path)) {
                script_camera_hint_message = queue->post_message_format("Press RB to enter %s", title);
            } else {
                auto const text = queue->format_action_message(&glyph.path, &glyph.text);
                queue->push_message_options();
                queue->mark_pushed_message_options();
                script_camera_hint_message = queue->post_message_format("Press %s to enter %s", text.c_str(), title);
                queue->pop_message_options();
            }
        } else if (auto const* const command = settings()->command_list.find_command(static_cast<std::uint8_t>(PlayCommand::change_view_type))) {
            std::string text;
            command->input_text(text, true);
            if (!text.empty()) {
                script_camera_hint_message = queue->post_message_format("Press %s to enter %s", text.c_str(), title);
            }
        }
    }
    if (nearest.get() != nearest_script_camera.get()) {
        nearest_script_camera = engine::IntrusivePointer<ExternalRideCamera>::retained(static_cast<ExternalRideCamera*>(nearest.get()));
    }
    if (enter && (views->is_fly_view() || views->is_walk_view())) {
        toggle_ride_view();
    }
}

void Play::apply_initial_view(PlayViews* views) {
    auto const initial_view = park->initial_view;
    if (initial_view == InitialView::fly || initial_view == InitialView::walk) {
        if (initial_view == InitialView::walk || head_mounted_mode()) {
            views->switch_to_walk_view(nullptr, FIRST_VIEW_TRANSITION);
        } else {
            views->switch_to_fly_view(nullptr, FIRST_VIEW_TRANSITION);
        }
        ride_hint_countdown = INITIAL_RIDE_HINT_COUNTDOWN;
        return;
    }
    auto const position = views->camera_setup.head_position;
    {
        auto const nearest = park->find_nearest_coaster(&position, -1.0f, false, 0, true, nullptr);
        auto* const coaster = static_cast<NLCoaster*>(nearest.get());
        if (coaster == nullptr) {
            views->switch_to_fly_view(nullptr, FIRST_VIEW_TRANSITION);
        } else {
            select_ride_of_coaster(coaster);
            if (park->initial_view == InitialView::ride_closest_train) {
                auto const train_index = coaster->nearest_train_index(position, FLT_MAX);
                if (train_index != -1) {
                    for (auto const& ride : rides) {
                        if (ride->coaster.get() == coaster) {
                            ride->select_train(train_index);
                            break;
                        }
                    }
                }
            }
            views->switch_to_ride_view(FIRST_VIEW_TRANSITION);
        }
    }
    ride_hint_countdown = INITIAL_RIDE_HINT_COUNTDOWN;
}

namespace {
std::uint32_t play_cursor_lock = 0;
}

bool Play::is_modifier_key(std::int32_t key) {
    switch (key) {
    case 0x3a:
    case 0x45:
    case 0x46:
    case 0x47:
    case 0x49:
    case 0x4a:
    case 0x68:
    case 0x69:
        return true;
    default:
        return false;
    }
}

SettingsCommand const* Play::command_for_key(std::int32_t key, MouseButton button) {
    for (auto const& entry : settings()->command_list.commands) {
        if (entry.key != 0 && entry.key == key) {
            return &entry;
        }
        if (entry.second_key != 0 && entry.second_key == key) {
            return &entry;
        }
        if (entry.button != MouseButton::none && entry.button == button) {
            return &entry;
        }
    }
    return nullptr;
}

SettingsCommand const* Play::command_for_button(MouseButton button) {
    for (auto const& entry : settings()->command_list.commands) {
        if (entry.button != MouseButton::none && entry.button == button) {
            return &entry;
        }
    }
    return nullptr;
}

void Play::post_head_mounted_display_message() {
    MainCommandQueue::instance()->post_message("This feature is not available in HMD VR mode");
}

void Play::relative_mouse_move(engine::gui::Point const* motion) {
    auto* const views = play_views_instance();
    if (views->ignore_input) {
        return;
    }
    auto const* const current_settings = settings();
    auto const sensitivity = current_settings->mouse_sensitivity_factor();
    auto const vertical = current_settings->mouse_invert_y ? -motion->y : motion->y;
    auto const yaw_delta = sensitivity * static_cast<float>(motion->x);
    auto const pitch_delta = sensitivity * static_cast<float>(vertical);
    views->rotate(yaw_delta, pitch_delta);
}

void Play::mouse_move(engine::gui::Point const* position) {
    auto* const views = play_views_instance();
    if (views == nullptr || !views->ignore_input) {
        return;
    }
    gui_mouse_move_event(position);
    auto& lock = play_cursor_lock;
    auto locked_by_play = lock != 0;
    if (locked_by_play) {
        locked_by_play = engine::gui::cursor_lock_id() == lock;
    }
    auto const& pointed = PointedObject::instance();
    auto const* const interaction = static_cast<NLInteractionObject const*>(pointed.object.get());
    if (pointed.source == PointerSource::mouse && interaction != nullptr && interaction->enabled &&
        interaction->pointing_state == PointingState::pointed_enabled) {
        auto const cursor = engine::gui::SystemCursor::for_type(engine::gui::SystemCursorType::pointing_hand);
        lock = engine::gui::set_cursor_lock(cursor.get());
        return;
    }
    if (locked_by_play) {
        lock = engine::gui::set_cursor_lock(nullptr);
    }
}

void Play::key_event(engine::KeyCode key, std::int32_t scan_code, engine::KeyAction action) {
    auto consumed = false;
    if (engine::gui::focus_view() != nullptr) {
        consumed = gui_key_event(key, scan_code, action);
    }
    if (action == engine::KeyAction::repeated || consumed) {
        return;
    }
    key_command(scan_code, MouseButton::none, action != engine::KeyAction::released);
}

void Play::key_command(std::int32_t key, MouseButton button, bool pressed) {
    auto const* const entry = command_for_key(key, button);
    if (entry == nullptr) {
        return;
    }
    auto const result = command(static_cast<PlayCommand>(entry->identifier), pressed ? 1.0f : 0.0f, pressed, {.modifier_key = is_modifier_key(key)});
    if (key == 0 || result == PlayCommandResult::ignored) {
        return;
    }
    engine::gui::suppress_next_character();
}

void Play::mouse_click(MouseButton button, engine::gui::ButtonAction state, engine::gui::Point const* position) {
    if (play_views_instance()->ignore_input && gui_mouse_click(static_cast<std::int32_t>(button), static_cast<std::int32_t>(state), position)) {
        return;
    }
    if (input_scope_active) {
        return;
    }
    if (button == MouseButton::middle && state == engine::gui::ButtonAction::pressed) {
        open_action_menu(ActionMenuSource::pointer);
        return;
    }
    if (state == engine::gui::ButtonAction::released || state == engine::gui::ButtonAction::pressed) {
        auto const* const entry = command_for_button(button);
        if (entry == nullptr) {
            return;
        }
        auto const pressed = state == engine::gui::ButtonAction::pressed;
        command(static_cast<PlayCommand>(entry->identifier), pressed ? 1.0f : 0.0f, pressed, {});
        return;
    }
    if (state != engine::gui::ButtonAction::double_clicked) {
        return;
    }
    if (auto const* const entry = command_for_button(button); entry != nullptr) {
        if (command(static_cast<PlayCommand>(entry->identifier), 1.0f, true, {}) == PlayCommandResult::exiting) {
            return;
        }
    }
    if (auto const* const entry = command_for_button(button); entry != nullptr) {
        command(static_cast<PlayCommand>(entry->identifier), 0.0f, false, {});
    }
}

PlayCommandResult Play::command(PlayCommand identifier, float value, bool pressed, PlayCommandOptions const& options) {
    auto const index = static_cast<std::size_t>(identifier);
    if (index < command_states.size()) {
        auto& state = command_states[index];
        if (!options.skip_state) {
            state.held = pressed;
            state.value = value;
        }
        if (pressed) {
            state.triggered = true;
        }
    }
    auto* const main = Main::instance();
    auto const hmd_active = engine::head_mounted_display() != nullptr;
    switch (identifier) {
    case PlayCommand::exit_menu:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        if (!settings()->quick_exit_with_escape) {
            return open_action_menu(ActionMenuSource::command);
        }
        if (quick_help_window != nullptr && quick_help_window->shown && !quick_help_window->fading_out) {
            quick_help_window->hide();
            quick_help_page = -1;
            return PlayCommandResult::handled;
        }
        exit_request = editor_available ? PlayExitRequest::editor : PlayExitRequest::main_menu;
        return PlayCommandResult::exiting;
    case PlayCommand::take_screenshot:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        if (hmd_active) {
            post_head_mounted_display_message();
            return PlayCommandResult::handled;
        }
        main->request_screenshot();
        return PlayCommandResult::handled;
    case PlayCommand::pause:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        set_paused(!paused);
        return PlayCommandResult::handled;
    case PlayCommand::increase_simulation_speed:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        increase_simulation_speed();
        return PlayCommandResult::handled;
    case PlayCommand::decrease_simulation_speed:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        decrease_simulation_speed();
        return PlayCommandResult::handled;
    case PlayCommand::quick_help:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        show_quick_help_page(1);
        return PlayCommandResult::handled;
    case PlayCommand::open_help:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        open_help();
        return PlayCommandResult::handled;
    case PlayCommand::fly_forward:
        view_movement_input().z = -value;
        stick_view_movement = options.from_stick;
        return PlayCommandResult::handled;
    case PlayCommand::fly_backward:
        view_movement_input().z = value;
        stick_view_movement = options.from_stick;
        return PlayCommandResult::handled;
    case PlayCommand::fly_left:
        view_movement_input().x = -value;
        stick_view_movement = options.from_stick;
        return PlayCommandResult::handled;
    case PlayCommand::fly_right:
        view_movement_input().x = value;
        stick_view_movement = options.from_stick;
        return PlayCommandResult::handled;
    case PlayCommand::fly_up:
        view_movement_input().y = value;
        stick_view_movement = options.from_stick;
        return PlayCommandResult::handled;
    case PlayCommand::fly_down:
        view_movement_input().y = -value;
        stick_view_movement = options.from_stick;
        return PlayCommandResult::handled;
    case PlayCommand::fly_faster:
        fast_view_movement = pressed;
        return PlayCommandResult::handled;
    case PlayCommand::fly_slower:
        slow_view_movement = pressed;
        return PlayCommandResult::handled;
    case PlayCommand::show_cursor:
        if (options.modifier_key) {
            cursor_shown = pressed;
            cursor_requested = pressed;
            if (!pressed) {
                engine::gui::set_focus_view(nullptr, engine::gui::FocusReason::pointer);
            }
            return PlayCommandResult::handled;
        }
        if (!pressed) {
            return PlayCommandResult::handled;
        }
        {
            auto const previously_shown = cursor_shown;
            cursor_shown = !previously_shown;
            cursor_requested = !previously_shown;
            if (previously_shown) {
                engine::gui::set_focus_view(nullptr, engine::gui::FocusReason::pointer);
            }
        }
        return PlayCommandResult::handled;
    case PlayCommand::video_export:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        if (hmd_active) {
            post_head_mounted_display_message();
            return PlayCommandResult::handled;
        }
        main->toggle_video_export();
        return PlayCommandResult::handled;
    case PlayCommand::poster_screenshot:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        if (hmd_active) {
            post_head_mounted_display_message();
            return PlayCommandResult::handled;
        }
        main->start_poster_screenshot();
        return PlayCommandResult::handled;
    case PlayCommand::cube_map_screenshot:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        if (hmd_active) {
            post_head_mounted_display_message();
            return PlayCommandResult::handled;
        }
        main->request_poster_screenshot();
        return PlayCommandResult::handled;
    case PlayCommand::weather_panel:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        toggle_weather_panel();
        return PlayCommandResult::handled;
    case PlayCommand::simulation_panel:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        toggle_simulation_panel();
        return PlayCommandResult::handled;
    case PlayCommand::debug_panel:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        toggle_debug_panel();
        return PlayCommandResult::handled;
    case PlayCommand::ride_list_panel:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        toggle_ride_list_panel();
        return PlayCommandResult::handled;
    case PlayCommand::ride_control_panel:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        toggle_ride_control_panel();
        return PlayCommandResult::handled;
    case PlayCommand::view_panel:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        toggle_view_panel();
        return PlayCommandResult::handled;
    case PlayCommand::change_view_type:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        toggle_ride_view();
        return PlayCommandResult::handled;
    case PlayCommand::change_view_mode:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        cycle_view_mode();
        return PlayCommandResult::handled;
    case PlayCommand::next_train:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        select_next_train();
        return PlayCommandResult::handled;
    case PlayCommand::next_car:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        select_next_car();
        return PlayCommandResult::handled;
    case PlayCommand::next_seat:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        select_next_seat();
        return PlayCommandResult::handled;
    case PlayCommand::show_messages:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        show_messages();
        return PlayCommandResult::handled;
    case PlayCommand::open_harness:
    case PlayCommand::close_harness:
    case PlayCommand::open_gates:
    case PlayCommand::close_gates:
    case PlayCommand::disengage_platform:
    case PlayCommand::engage_platform:
    case PlayCommand::unlock_flyer_car:
    case PlayCommand::lock_flyer_car:
    case PlayCommand::dispatch: {
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        auto* const ride = current_ride();
        if (ride == nullptr) {
            return PlayCommandResult::handled;
        }
        auto const& camera_position = play_views_instance()->perspective_view.view_state.camera_position;
        switch (identifier) {
        case PlayCommand::open_harness:
            ride->open_harness(camera_position);
            break;
        case PlayCommand::close_harness:
            ride->close_harness(camera_position);
            break;
        case PlayCommand::open_gates:
            ride->open_gates(camera_position);
            break;
        case PlayCommand::close_gates:
            ride->close_gates(camera_position);
            break;
        case PlayCommand::disengage_platform:
            ride->disengage_platform(camera_position);
            break;
        case PlayCommand::engage_platform:
            ride->engage_platform(camera_position);
            break;
        case PlayCommand::unlock_flyer_car:
            ride->unlock_flyer_car(camera_position);
            break;
        case PlayCommand::lock_flyer_car:
            ride->lock_flyer_car(camera_position);
            break;
        default:
            ride->dispatch(camera_position);
            break;
        }
        return PlayCommandResult::handled;
    }
    case PlayCommand::emergency_stop: {
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        auto* const ride = current_ride();
        if (ride == nullptr) {
            return PlayCommandResult::handled;
        }
        ride->set_emergency_stop(!ride->emergency_stop());
        auto const name = ride->name();
        auto const* const state_text = ride->emergency_stop() ? "On" : "Off";
        MainCommandQueue::instance()->post_message_format("%s: Emergency Stop %s", name.c_str(), state_text);
        return PlayCommandResult::handled;
    }
    case PlayCommand::recenter_vr:
        main->reset_head_mounted_view();
        return PlayCommandResult::handled;
    case PlayCommand::action:
        if (!pressed) {
            return PlayCommandResult::ignored;
        }
        trigger_pointed_object_action();
        return PlayCommandResult::handled;
    case PlayCommand::custom_0:
    case PlayCommand::custom_1:
    case PlayCommand::custom_2:
    case PlayCommand::custom_3:
    case PlayCommand::custom_4:
    case PlayCommand::custom_5:
    case PlayCommand::custom_6:
    case PlayCommand::custom_7:
    case PlayCommand::custom_8:
    case PlayCommand::custom_9:
        return PlayCommandResult::handled;
    case PlayCommand::log_renderer_calls:
        return pressed ? PlayCommandResult::handled : PlayCommandResult::ignored;
    }
    return PlayCommandResult::ignored;
}

namespace {
constexpr std::size_t COMMAND_STATE_COUNT = 58;

constexpr std::uint32_t MAXIMUM_SAMPLE_MILLISECONDS = 200;

void store_time_service_for_play(std::uint8_t paused) {
    auto* const time_service = &engine::engine_time();
    time_service->reset();
    time_service->set_maximum_frame_duration(0.2);
    time_service->maximum_sample_milliseconds = MAXIMUM_SAMPLE_MILLISECONDS;
    time_service->time_factor = 1.0f;
    time_service->paused = paused;
    target_view_distance = 0;
    target_view_distance_valid = false;
    depth_of_field_distance = 0;
    depth_of_field_velocity = 0;
    update_depth_of_field_parameters();
}

void store_renderer_screen_saver(std::uint8_t allowed) {
    engine::Renderer::instance()->set_boolean(engine::RendererBoolean::screen_saver_allowed, allowed);
}
}

Play::Play(Park* played_park, bool from_editor)
    : park(played_park),
      script_runner(engine::System::processor_information(engine::ProcessorInformation::logical_processor_count) > 1,
                    VersionNumber{.major_version = 2, .minor_version = 6, .revision = 8, .build = 2}.is_newer_than(played_park->info_version),
                    played_park->file_path().text.empty() ? &engine::application_directory() : &played_park->file_path()) {
    editor_available = from_editor;
    turn_gesture = std::make_unique<PlayTurnGesture>();
    control_panel_bitmap_cache.reset(new BitmapCache());
    command_states.resize(COMMAND_STATE_COUNT);
    TimeStatistics::instance()->frame_count = 0;
    nearest_coaster_search.reset(new DetectNearestCoasterRunnable(park));
    store_time_service_for_play(paused);
    saved_screen_saver_allowed =
        engine::Renderer::instance()->get_boolean(engine::RendererBoolean::screen_saver_allowed);
    store_renderer_screen_saver(0);
    auto* const queue = MainCommandQueue::instance();
    auto* const options = &queue->options[static_cast<std::size_t>(queue->options_depth)];
    options->centered = head_mounted_mode();
}

Play::~Play() {
    store_renderer_screen_saver(saved_screen_saver_allowed);
    store_time_service_for_play(paused);
    if (nearest_coaster_search != nullptr) {
        if (nearest_coaster_search->finished_flag) {
            nearest_coaster_search->wait_until_finished();
        }
        nearest_coaster_search.reset();
    }
    set_listener_train(nullptr);
    auto* const vibration = controller_vibration_instance.get();
    vibration->reset();
    vibration->apply(false);
    nearest_script_camera.reset();
    events.current.reset();
    turn_gesture.reset();
    control_panel_bitmap_cache.reset();
    controller_mapping_overview_panel.reset();
    controller_mapping_panel.reset();
    quick_help_window.reset();
    view_panel.reset();
    ride_control_panel.reset();
    ride_list_panel.reset();
    weather_panel.reset();
    developer_panel.reset();
    debug_panel.reset();
    simulation_panel.reset();
}

PlayCommandState* Play::command_state(std::uint32_t index) const {
    if (index >= command_states.size()) {
        return nullptr;
    }
    return const_cast<PlayCommandState*>(command_states.data() + index);
}

namespace {
constexpr float MINIMUM_FIELD_OF_VIEW = 30.0f;

constexpr std::int32_t ENGINE_TEST_PARAMETER_COUNT = 8;

constexpr std::size_t TEST_PARAMETER_NAME_CAPACITY = 100;

struct GuardRestore {
    bool& guard;
    bool previous;

    ~GuardRestore() {
        guard = previous;
    }
};
}

void Play::update_field_of_view_label() {
    auto* const window = view_panel.get();
    if (window == nullptr) {
        return;
    }
    auto label = window->find_label_view("fovangle.label");
    if (label.get() == nullptr) {
        return;
    }
    auto const text = engine::formatted_text("%d\xc2\xb0", settings()->field_of_view_degrees);
    label->set_text(text.c_str());
}

engine::gui::Window* Play::view_panel_window() {
    if (view_panel != nullptr) {
        return view_panel.get();
    }
    engine::IntrusivePointer<engine::RefObject> const callback{new engine::gui::ObjectEventCallbackMemberImpl<Play>(this, &Play::view_panel_event)};
    {
        engine::FilePath const path("base:data/gui/play/viewpanel.xml");
        view_panel = engine::gui::load_window_file(path, callback.get(), nullptr);
    }
    auto* const head_mounted_display = engine::head_mounted_display();
    auto const without_head_mounted_display = head_mounted_display == nullptr;
    std::uint8_t depth_of_field = 0;
    std::uint8_t manual_distance = 0;
    if (head_mounted_display == nullptr && settings()->depth_of_field) {
        manual_distance = settings()->depth_of_field_manual_mode;
        depth_of_field = 1;
    }
    auto* const window = view_panel.get();
    window->set_view_visible("motionblur.label", false);
    window->set_view_visible("motionblur.slider", false);
    window->set_view_boolean("shakes.checkbox", settings()->ride_view_shakes);
    window->set_view_boolean("springs.checkbox", settings()->ride_view_springs);
    window->set_view_boolean("clip.checkbox", settings()->fly_view_clip);
    window->set_view_enabled("lookahead.checkbox", without_head_mounted_display);
    if (head_mounted_display != nullptr) {
        window->set_view_boolean("lookahead.checkbox", false);
    } else {
        window->set_view_boolean("lookahead.checkbox", settings()->ride_view_look_ahead);
        window->set_view_boolean("dof.checkbox", depth_of_field);
        window->set_view_numeric("dof.slider", depth_of_field != 0 ? static_cast<double>(settings()->depth_of_field_intensity) : 0.0);
        window->set_view_boolean("dofautomatic.checkbox", manual_distance ^ 1);
        window->set_view_numeric("dofdistance.slider", manual_distance != 0 ? static_cast<double>(settings()->depth_of_field_manual_distance) : 0.0);
    }
    window->set_view_enabled("dof.checkbox", without_head_mounted_display);
    window->set_view_enabled("dof.slider", depth_of_field != 0);
    window->set_view_enabled("dofautomatic.checkbox", depth_of_field != 0);
    window->set_view_enabled("dofdistance.slider", manual_distance != 0);
    window->set_view_boolean("lensflares.checkbox", settings()->lens_flares);
    window->set_view_boolean("bloom.checkbox", head_mounted_display != nullptr ? settings()->bloom_effect_vr : settings()->bloom_effect);
    window->set_view_boolean("sunshaft.checkbox", settings()->sun_shafts);
    window->set_view_enabled("chromaticabberation.checkbox", without_head_mounted_display);
    window->set_view_boolean("chromaticabberation.checkbox", head_mounted_display != nullptr ? false : settings()->chromatic_aberration_effect != 0);
    {
        auto field_of_view = window->find_slider_view("fovangle.slider");
        if (field_of_view.get() != nullptr) {
            field_of_view->set_enabled(without_head_mounted_display);
            field_of_view->set_range(90.0, 30.0);
            field_of_view->set_numeric_value(static_cast<double>(settings()->field_of_view_degrees));
        }
    }
    update_field_of_view_label();
    return view_panel.get();
}

bool Play::view_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (depth_of_field_update_guard) {
        return false;
    }
    auto const head_mounted = head_mounted_mode();
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::numeric_value_changed)) {
        if (source->has_identifier("fovangle.slider")) {
            if (head_mounted != 0) {
                return true;
            }
            auto const value = static_cast<float>(engine::gui::object_event_number(data));
            auto const limited = std::fmin(value, 90.0f);
            auto const clamped = value > MINIMUM_FIELD_OF_VIEW ? limited : MINIMUM_FIELD_OF_VIEW;
            auto const rounding = !(clamped >= 0.0f) ? -0.49999988f : 0.5f;
            auto const degrees = static_cast<std::int32_t>(clamped + rounding);
            auto* const current = mutable_settings();
            current->field_of_view_degrees = degrees;
            current->field_of_view_radians = static_cast<float>(engine::radians(static_cast<double>(degrees)));
            update_field_of_view_label();
            return true;
        }
        if (source->has_identifier("dof.slider")) {
            if (head_mounted != 0) {
                return true;
            }
            mutable_settings()->depth_of_field_intensity = static_cast<float>(engine::gui::object_event_number(data));
            return true;
        }
        if (!source->has_identifier("dofdistance.slider")) {
            return false;
        }
        if (head_mounted != 0) {
            return true;
        }
        mutable_settings()->depth_of_field_manual_distance = static_cast<float>(engine::gui::object_event_number(data));
        return true;
    }
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        return false;
    }
    if (source->has_identifier("shakes.checkbox")) {
        mutable_settings()->ride_view_shakes = data->argument != 0;
        return true;
    }
    if (source->has_identifier("dof.checkbox")) {
        if (head_mounted != 0) {
            return true;
        }
        auto* const window = source->containing_window();
        auto const enabled = data->argument != 0;
        mutable_settings()->depth_of_field = enabled;
        window->set_view_enabled("dof.slider", enabled);
        window->set_view_enabled("dofautomatic.checkbox", enabled);
        GuardRestore const restore{depth_of_field_update_guard, depth_of_field_update_guard};
        depth_of_field_update_guard = true;
        window->set_view_numeric("dof.slider", data->argument != 0 ? static_cast<double>(settings()->depth_of_field_intensity) : 0.0);
        return true;
    }
    if (source->has_identifier("dofautomatic.checkbox")) {
        if (head_mounted != 0) {
            return true;
        }
        if (!settings()->depth_of_field) {
            return true;
        }
        mutable_settings()->depth_of_field_manual_mode = data->argument == 0;
        auto* const window = source->containing_window();
        window->set_view_enabled("dofdistance.slider", settings()->depth_of_field_manual_mode);
        return true;
    }
    if (source->has_identifier("lensflares.checkbox")) {
        mutable_settings()->lens_flares = data->argument != 0;
        return true;
    }
    if (source->has_identifier("bloom.checkbox")) {
        auto const enabled = data->argument != 0;
        *std::next(&mutable_settings()->bloom_effect, head_mounted) = enabled;
        engine::set_engine_option(engine::EngineOption::bloom, enabled);
        return true;
    }
    if (source->has_identifier("sunshaft.checkbox")) {
        auto const enabled = data->argument != 0;
        mutable_settings()->sun_shafts = enabled;
        engine::set_engine_option(engine::EngineOption::sun_shafts, enabled);
        return true;
    }
    if (source->has_identifier("springs.checkbox")) {
        mutable_settings()->ride_view_springs = data->argument != 0;
        return true;
    }
    if (source->has_identifier("lookahead.checkbox")) {
        if (head_mounted != 0) {
            return true;
        }
        mutable_settings()->ride_view_look_ahead = data->argument != 0;
        return true;
    }
    if (source->has_identifier("clip.checkbox")) {
        mutable_settings()->fly_view_clip = data->argument != 0;
        return true;
    }
    if (!source->has_identifier("chromaticabberation.checkbox")) {
        return false;
    }
    if (head_mounted != 0) {
        return true;
    }
    mutable_settings()->chromatic_aberration_effect = data->argument != 0;
    return true;
}

engine::gui::Window* Play::debug_panel_window() {
    if (debug_panel != nullptr) {
        return debug_panel.get();
    }
    debug_panel_labels_set = false;
    engine::IntrusivePointer<engine::RefObject> const callback{new engine::gui::ObjectEventCallbackMemberImpl<Play>(this, &Play::debug_panel_event)};
    {
        engine::FilePath const path("base:data/gui/play/pubdebugwindow.xml");
        debug_panel = engine::gui::load_window_file(path, callback.get(), nullptr);
    }
    if (!developer_mode()) {
        debug_panel->set_view_visible("devel.button", false);
    }
    return debug_panel.get();
}

engine::gui::Window* Play::developer_panel_window() {
    if (developer_panel != nullptr) {
        return developer_panel.get();
    }
    developer_panel_labels_set = false;
    engine::IntrusivePointer<engine::RefObject> const callback{new engine::gui::ObjectEventCallbackMemberImpl<Play>(this, &Play::developer_panel_event)};
    {
        engine::FilePath const path("base:data/gui/play/debugwindow.xml");
        developer_panel = engine::gui::load_window_file(path, callback.get(), nullptr);
    }
    developer_panel->set_view_visible("hdrcontrol.slider", true);
    developer_panel->set_view_visible("autohdriris.checkbox", true);
    developer_panel->set_view_visible("hdrmin.label", true);
    developer_panel->set_view_visible("hdrmax.label", true);
    {
        auto exposure_slider = developer_panel->find_slider_view("hdrcontrol.slider");
        if (exposure_slider.get() != nullptr) {
            auto const minimum = engine::minimum_exposure();
            auto const maximum = engine::maximum_exposure();
            exposure_slider->set_range(static_cast<double>(minimum * 0.666f),
                                              static_cast<double>(maximum * 1.5f));
        }
    }
    for (std::int32_t index = 0; index < ENGINE_TEST_PARAMETER_COUNT; ++index) {
        auto const value = engine::engine_test_parameter(index);
        std::array<char, TEST_PARAMETER_NAME_CAPACITY> name;
        std::snprintf(name.data(), name.size(), "testparameter%d.slider", index);
        auto parameter_slider = developer_panel->find_slider_view(name.data());
        if (parameter_slider.get() != nullptr) {
            parameter_slider->set_range(-1.0, 1.0);
            parameter_slider->set_numeric_value(value);
        }
    }
    return developer_panel.get();
}

bool Play::developer_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        if (!source->has_identifier("autohdriris.checkbox")) {
            return false;
        }
        engine::automatic_exposure_iris() = data->argument != 0;
        return true;
    }
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::numeric_value_changed)) {
        return false;
    }
    if (source->has_identifier("hdrcontrol.slider")) {
        if (engine::automatic_exposure_iris() == 0) {
            engine::set_exposure(static_cast<float>(engine::gui::object_event_number(data)));
        }
        return true;
    }
    auto const& identifier = source->identifier;
    if (!engine::starts_with(identifier.c_str(), "testparameter")) {
        return false;
    }
    if (!engine::ends_with(identifier, ".slider")) {
        return false;
    }
    std::int32_t index = 0;
    if (std::sscanf(identifier.c_str() + 13, "%d", &index) != 1) {
        return false;
    }
    if (static_cast<std::uint32_t>(index) > 7) {
        return false;
    }
    engine::set_engine_test_parameter(index, engine::gui::object_event_number(data));
    return true;
}

engine::gui::Window* Play::weather_panel_window() {
    if (weather_panel != nullptr) {
        return weather_panel.get();
    }
    engine::IntrusivePointer<engine::RefObject> const callback{new engine::gui::ObjectEventCallbackMemberImpl<Play>(this, &Play::weather_panel_event)};
    {
        engine::FilePath const path("base:data/gui/play/weathercontrolwindow.xml");
        weather_panel = engine::gui::load_window_file(path, callback.get(), nullptr);
    }
    {
        auto time_of_day = weather_panel->find_slider_view("timeofday.slider");
        if (time_of_day.get() != nullptr) {
            time_of_day->set_range(24.0, 0.0);
        }
    }
    return weather_panel.get();
}

bool Play::weather_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (slider_update_guard) {
        return false;
    }
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::numeric_value_changed)) {
        return false;
    }
    if (source->has_identifier("rainintensity.slider")) {
        auto* const weather = park->weather.get();
        if (weather == nullptr) {
            return false;
        }
        weather->set_rain_intensity(static_cast<float>(engine::gui::object_event_number(data)));
        return false;
    }
    if (source->has_identifier("snowintensity.slider")) {
        auto* const weather = park->weather.get();
        if (weather == nullptr) {
            return false;
        }
        weather->set_snow_intensity(static_cast<float>(engine::gui::object_event_number(data)));
        return false;
    }
    if (source->has_identifier("fogintensity.slider")) {
        auto* const weather = park->weather.get();
        if (weather == nullptr) {
            return false;
        }
        auto const density = fog_density_from_slider_value(engine::gui::object_event_number(data));
        weather->set_fog_intensity(fog_intensity_from_density(static_cast<float>(density)));
        return false;
    }
    if (source->has_identifier("windintensity.slider")) {
        auto* const weather = park->weather.get();
        if (weather == nullptr) {
            return false;
        }
        weather->set_wind_intensity(static_cast<float>(engine::gui::object_event_number(data)));
        return false;
    }
    if (source->has_identifier("overcast.slider")) {
        auto* const weather = park->weather.get();
        if (weather == nullptr) {
            return false;
        }
        weather->set_overcast_intensity(static_cast<float>(engine::gui::object_event_number(data)));
        return false;
    }
    if (source->has_identifier("cloud.slider")) {
        auto* const weather = park->weather.get();
        if (weather == nullptr) {
            return false;
        }
        weather->set_cloud_intensity(static_cast<float>(engine::gui::object_event_number(data)));
        return false;
    }
    if (source->has_identifier("thunder.slider")) {
        auto* const weather = park->weather.get();
        if (weather == nullptr) {
            return false;
        }
        weather->set_thunder_intensity(static_cast<float>(engine::gui::object_event_number(data)));
        return false;
    }
    if (!source->has_identifier("timeofday.slider")) {
        return false;
    }
    auto* const day_sim = park->day_sim.get();
    if (day_sim == nullptr) {
        return true;
    }
    day_sim->set_time_of_day(static_cast<float>(engine::gui::object_event_number(data)));
    Main::instance()->refresh_reflections();
    return true;
}

engine::gui::Window* Play::ride_list_window() {
    if (ride_list_panel != nullptr) {
        return ride_list_panel.get();
    }
    engine::IntrusivePointer<engine::RefObject> const callback{new engine::gui::ObjectEventCallbackMemberImpl<Play>(this, &Play::ride_list_event)};
    {
        engine::FilePath const path("base:data/gui/play/ridelistwindow.xml");
        ride_list_panel = engine::gui::load_window_file(path, callback.get(), nullptr);
    }
    ride_list_panel->set_view_boolean("autoswitch.checkbox", settings()->auto_switch_nearest_ride);
    return ride_list_panel.get();
}

namespace {
struct RideListEntry {
    std::string name;
    std::string lowered_name;
    std::int32_t ride_index = 0;
};

struct RideListEntryLess {
    bool operator()(RideListEntry const& first, RideListEntry const& second) const {
        return first.lowered_name < second.lowered_name;
    }
};
}

void Play::refresh_ride_list_window() {
    auto* const window = ride_list_window();
    auto list_view = window->find_list_view("ride.list");
    if (list_view.get() == nullptr) {
        return;
    }
    list_view->clear_items(false);
    std::vector<RideListEntry> entries;
    entries.reserve(rides.size());
    std::int32_t position = 0;
    for (auto const& ride : rides) {
        auto& entry = entries.emplace_back();
        entry.name = ride->name();
        entry.lowered_name = entry.name;
        engine::to_lower(entry.lowered_name);
        entry.ride_index = position;
        ++position;
    }
    std::sort(entries.begin(), entries.end(), RideListEntryLess{});
    std::int32_t selected = -1;
    std::int32_t row = 0;
    for (auto& entry : entries) {
        auto item = engine::gui::ListItem::create_with_text(&entry.name);
        engine::IntrusivePointer<IntAsRefObject> const object{new IntAsRefObject(entry.ride_index)};
        item->set_user_object(object.get());
        list_view->add_item(std::move(item), false);
        if (entry.ride_index == current_ride_index) {
            selected = row;
        }
        ++row;
    }
    list_view->set_selected_index(selected, false);
    list_view->layout();
}

std::int32_t Play::ride_index_of_list_item(engine::gui::ListView* list_view, std::int32_t row) {
    ASSERT(list_view != nullptr);
    if (row < 0) {
        return -1;
    }
    if (static_cast<std::int32_t>(rides.size()) <= row) {
        return -1;
    }
    auto* const item = list_view->item(row);
    if (item == nullptr) {
        return -1;
    }
    auto* const user_object = item->user_object.get();
    if (user_object == nullptr) {
        return -1;
    }
    auto const* const value = dynamic_cast<IntAsRefObject const*>(user_object);
    if (value == nullptr) {
        return -1;
    }
    return value->value;
}

engine::gui::Window* Play::ride_control_window() {
    engine::JobState job;
    auto* window = ride_control_panel.get();
    if (window != nullptr) {
        return window;
    }
    {
        ImageBitmapLoaderAssigner assigner(control_panel_bitmap_cache.get());
        {
            engine::FilePath const path("base:data/gui/play/ridepanel.xml");
            ride_control_panel = engine::gui::load_window_file(path, nullptr, nullptr);
        }
        window = ride_control_panel.get();
        window->content_view_object()->iterate(&assigner);
        auto const alpha = settings()->ride_panel_alpha;
        auto const limited = std::fmin(alpha, 1.0f);
        window->fade = alpha > 0.0f ? limited : 0.0f;
        auto tab = window->find_tab_view("tab");
        if (tab.get() != nullptr) {
            tab->set_font_name("cplabel");
        }
        engine::IntrusivePointer<ControlPanelKnobView> knob;
        {
            std::string const name = "transparency.knob";
            knob.reset(new ControlPanel13StateSwitchView(&job, nullptr, name, control_panel_bitmap_cache.get()));
        }
        {
            auto const view = engine::IntrusivePointer<engine::RefObject>::retained(&engine::reference_counted_part(*knob));
            auto* const knob_view = view.get();
            replace_control_view(window, "transparency.image", &knob_view);
        }
        knob.reset();
        tab = {};
    }
    return ride_control_panel.get();
}

namespace {
constexpr std::array<float, 7> SIMULATION_SPEED_STEPS = {0.25f, 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f};

void append_event(PlayEventList& events, std::unique_ptr<PlayEvent> event) {
    auto* link = &events.current;
    while (*link != nullptr) {
        link = &(*link)->next;
    }
    *link = std::move(event);
}
}

bool Play::window_is_visible(engine::gui::Window const* window) {
    return window != nullptr && window->shown && !window->fading_out;
}

bool Play::is_hidden_or_fading_out(engine::gui::Window const* window) {
    return !window->shown || window->fading_out;
}

std::unique_ptr<PlayEvent> Play::new_fade_event(bool fade_in) {
    return std::make_unique<PlayFadeEvent>(fade_in);
}

std::unique_ptr<PlayEvent> Play::new_ride_action_event(RideAction action) {
    return std::make_unique<PlayRideActionEvent>(action);
}

void Play::select_ride(std::int32_t index) {
    auto const previous = current_ride_index;
    auto const count = rides.size();
    auto const valid = index >= 0 && static_cast<std::uint64_t>(static_cast<std::uint32_t>(index)) < count;
    auto const selected = valid ? index : -1;
    current_ride_index = selected;
    if (selected == previous) {
        return;
    }
    mark_active_ride(selected);
}

void Play::place_ride_control_window(engine::gui::Window* window) {
    auto const& frame = ride_control_frame;
    if (frame.width >= 1 && frame.height >= 1) {
        window->set_frame(frame.x, frame.y, frame.width, frame.height);
    }
    if (ride_control_tab != -1) {
        window->set_view_integer("tab", ride_control_tab);
    }
}

bool Play::debug_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        return false;
    }
    if (!source->has_identifier("devel.button")) {
        return false;
    }
    auto* const window = developer_panel_window();
    if (window != nullptr && is_hidden_or_fading_out(window)) {
        window->show();
        request_panel_cursor();
    }
    return true;
}

bool Play::ride_list_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::item_double_clicked)) {
        if (!source->has_identifier("ride.list")) {
            return false;
        }
        auto* const list_view = dynamic_cast<engine::gui::ListView*>(source);
        auto const previous = current_ride_index;
        select_ride(ride_index_of_list_item(list_view, data->argument));
        if (current_ride_index != previous && window_is_visible(ride_control_panel.get())) {
            refresh_ride_control_window();
            return true;
        }
        if (window_is_visible(ride_control_panel.get())) {
            return true;
        }
        if (static_cast<std::size_t>(PlayCommand::ride_control_panel) < command_states.size()) {
            command_states[static_cast<std::size_t>(PlayCommand::ride_control_panel)].triggered = true;
        }
        toggle_ride_control_panel();
        return true;
    }
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::selection_changed)) {
        if (!source->has_identifier("ride.list")) {
            return false;
        }
        auto* const list_view = dynamic_cast<engine::gui::ListView*>(source);
        auto const previous = current_ride_index;
        select_ride(ride_index_of_list_item(list_view, data->argument));
        if (current_ride_index == previous) {
            return true;
        }
        if (window_is_visible(ride_control_panel.get())) {
            refresh_ride_control_window();
        }
        return true;
    }
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        return false;
    }
    if (!source->has_identifier("autoswitch.checkbox")) {
        return false;
    }
    mutable_settings()->auto_switch_nearest_ride = data->argument != 0;
    return true;
}

void Play::refresh_ride_control_window() {
    engine::JobState job;
    auto panel_alpha = settings()->ride_panel_alpha;
    auto const previous = current_ride_index;
    std::int32_t selected = -1;
    auto clears_active = true;
    if (previous < 0) {
        current_ride_index = -1;
        clears_active = previous != -1;
    } else {
        selected = static_cast<std::uint64_t>(static_cast<std::uint32_t>(previous)) < rides.size() ? previous : -1;
        current_ride_index = -1;
    }
    if (clears_active) {
        for (auto const& ride : rides) {
            ride->active = false;
        }
    }
    auto* window = ride_control_panel.get();
    auto was_visible = false;
    if (window == nullptr) {
        ride_control_frame = {.x = 0, .y = 0, .width = 0, .height = 0};
    } else {
        panel_alpha = window->fade;
        ride_control_frame = {.x = window->rect.x, .y = window->rect.y, .width = window->rect.width, .height = window->rect.height};
        ride_control_tab = -1;
        if (!window->get_view_integer("tab", &ride_control_tab)) {
            ride_control_tab = -1;
        }
        auto discards = true;
        if (!ride_control_panel->shown) {
            was_visible = false;
        } else {
            was_visible = !ride_control_panel->fading_out;
            if (!ride_control_panel->fading_out) {
                ride_control_panel->hide();
                if (ride_control_panel == nullptr) {
                    was_visible = true;
                    discards = false;
                }
            }
        }
        if (discards) {
            ride_control_panel.reset();
        }
    }
    auto panel = engine::IntrusivePointer<engine::gui::Window>::retained(ride_control_window());
    auto* const selected_ride = selected == -1 ? nullptr : rides[static_cast<std::size_t>(selected)].get();
    panel->fade = panel_alpha > 0.0f ? std::fmin(panel_alpha, 1.0f) : 0.0f;
    build_ride_control_panel(&job, selected_ride, panel.get(), control_panel_bitmap_cache.get());
    place_ride_control_window(panel.get());
    if (was_visible) {
        auto* const current = ride_control_panel.get();
        if (current != nullptr && (!current->shown || current->fading_out)) {
            place_ride_control_window(current);
            current->show();
            request_panel_cursor();
        }
    }
    panel.reset();
    auto const after_build = current_ride_index;
    auto const final_selected = selected >= 0 && static_cast<std::uint64_t>(static_cast<std::uint32_t>(selected)) < rides.size() ? selected : -1;
    current_ride_index = final_selected;
    if (final_selected != after_build) {
        mark_active_ride(final_selected);
    }
    if (final_selected < 0 || static_cast<std::uint64_t>(static_cast<std::uint32_t>(final_selected)) >= rides.size()) {
        return;
    }
    auto* const ride = rides[static_cast<std::size_t>(final_selected)].get();
    auto const control_count = static_cast<std::uint32_t>(ride->controls.size());
    auto const time = frame_start_milliseconds;
    auto* events_reference = &events;
    for (std::uint64_t index = 0; index < control_count; ++index) {
        ASSERT_VECTOR_INDEX(index, ride->controls.size());
        auto* const control = ride->controls[index].get();
        auto const was_active = control->active;
        control->active = false;
        control->update(time, &events_reference);
        control->active = was_active;
    }
}

void Play::toggle_simulation_panel() {
    auto* const window = simulation_panel_window();
    if (is_hidden_or_fading_out(window)) {
        window->show();
        engine::gui::set_focus_view(nullptr, engine::gui::FocusReason::pointer);
        return;
    }
    window->hide();
}

void Play::toggle_debug_panel() {
    auto* const window = debug_panel_window();
    if (is_hidden_or_fading_out(window)) {
        window->show();
        engine::gui::set_focus_view(nullptr, engine::gui::FocusReason::pointer);
        return;
    }
    window->hide();
}

void Play::toggle_weather_panel() {
    auto* const window = weather_panel_window();
    if (is_hidden_or_fading_out(window)) {
        window->show();
        request_panel_cursor();
        return;
    }
    window->hide();
}

void Play::toggle_view_panel() {
    auto* const window = view_panel_window();
    if (is_hidden_or_fading_out(window)) {
        window->show();
        request_panel_cursor();
        return;
    }
    window->hide();
}

void Play::toggle_ride_list_panel() {
    auto* const window = ride_list_window();
    if (is_hidden_or_fading_out(window)) {
        refresh_ride_list_window();
        window->show();
        request_panel_cursor();
        return;
    }
    window->hide();
}

void Play::toggle_ride_control_panel() {
    auto* const window = ride_control_window();
    if (!is_hidden_or_fading_out(window)) {
        auto* const panel = ride_control_panel.get();
        if (panel == nullptr || !panel->shown || panel->fading_out) {
            return;
        }
        panel->hide();
        return;
    }
    refresh_ride_control_window();
    auto* const panel = ride_control_panel.get();
    if (panel == nullptr) {
        return;
    }
    if (!is_hidden_or_fading_out(panel)) {
        return;
    }
    if (ride_control_frame.width >= 1 && ride_control_frame.height >= 1) {
        panel->set_frame(ride_control_frame.x, ride_control_frame.y, ride_control_frame.width, ride_control_frame.height);
    }
    if (ride_control_tab != -1) {
        panel->set_view_integer("tab", ride_control_tab);
    }
    panel->show();
    request_panel_cursor();
}

void Play::request_panel_cursor() {
    if (!head_mounted_mode() || (!controller_input_active && !head_mounted_pointer_active)) {
        cursor_shown = true;
    }
}

void Play::open_help() {
    if (help_window_visible()) {
        close_help_window();
        return;
    }
    HelpBrowser::open_page("index.html");
    request_panel_cursor();
}

void Play::show_messages() {
    if (status_window_visible()) {
        hide_status_window();
        return;
    }
    show_status_window();
    request_panel_cursor();
}

void Play::select_next_car() {
    auto* const views = play_views_instance();
    if (views != nullptr && views->is_external_ride_view() && nearest_script_camera != nullptr) {
        auto& camera = *nearest_script_camera;
        camera.car_index = (camera.car_index >= 0 ? camera.car_index : -1) + 1;
        return;
    }
    if (auto* const ride = current_ride(); ride != nullptr) {
        ride->select_next_car();
    }
}

void Play::select_next_seat() {
    auto* const views = play_views_instance();
    if (views != nullptr && views->is_external_ride_view() && nearest_script_camera != nullptr) {
        auto& camera = *nearest_script_camera;
        camera.seat_index = (camera.seat_index >= 0 ? camera.seat_index : -1) + 1;
        return;
    }
    if (auto* const ride = current_ride(); ride != nullptr) {
        ride->select_next_seat();
    }
}

void Play::toggle_ride_view() {
    auto* const views = play_views_instance();
    if (views == nullptr) {
        return;
    }
    auto kind = PlayViewType::walk;
    auto index = PlayViewCycleSlot::ride;
    auto const state = views->cycle_state(&kind, &index);
    if (state == ViewCycleState::external_ride) {
        views->apply_view_transition();
        return;
    }
    if (state == ViewCycleState::cycling) {
        if (index == PlayViewCycleSlot::fly_by || index == PlayViewCycleSlot::pursuit) {
            views->switch_to_free_view(nullptr, 0);
            return;
        }
        views->apply_view_transition();
        return;
    }
    auto* const camera = nearest_script_camera.get();
    if (camera == nullptr) {
        views->switch_to_ride_view(0);
        return;
    }
    views->switch_to_external_camera(camera, 0);
    auto const* const current = nearest_script_camera.get();
    if (current->hints.empty()) {
        return;
    }
    build_controller_mapping_window();
    show_ride_hint();
}

void Play::select_next_train() {
    if (events.current != nullptr) {
        return;
    }
    append_event(events, new_fade_event(false));
    append_event(events, new_ride_action_event(RideAction::next_train));
    append_event(events, new_fade_event(true));
}

void Play::select_next_ride() {
    if (events.current != nullptr) {
        return;
    }
    append_event(events, new_fade_event(false));
    append_event(events, new_ride_action_event(RideAction::next_ride));
    append_event(events, new_fade_event(true));
}

void Play::select_nearest_station() {
    if (events.current != nullptr) {
        return;
    }
    append_event(events, new_fade_event(false));
    append_event(events, new_ride_action_event(RideAction::nearest_station));
    append_event(events, new_fade_event(true));
}

void Play::increase_simulation_speed() {
    auto& factor = engine::engine_time().time_factor;
    auto const current = factor;
    for (std::size_t index = 0; index + 1 < SIMULATION_SPEED_STEPS.size(); ++index) {
        if (current == SIMULATION_SPEED_STEPS[index]) {
            factor = SIMULATION_SPEED_STEPS[index + 1];
            MainCommandQueue::instance()->post_message_format("Increasing Sim Speed: x%g", factor);
            return;
        }
    }
    if (current == SIMULATION_SPEED_STEPS.back()) {
        return;
    }
    factor = 1.0f;
}

void Play::decrease_simulation_speed() {
    auto& factor = engine::engine_time().time_factor;
    auto const current = factor;
    if (current == SIMULATION_SPEED_STEPS.front()) {
        return;
    }
    for (std::size_t index = 1; index < SIMULATION_SPEED_STEPS.size(); ++index) {
        if (current == SIMULATION_SPEED_STEPS[index]) {
            factor = SIMULATION_SPEED_STEPS[index - 1];
            MainCommandQueue::instance()->post_message_format("Decreasing Sim Speed: x%g", factor);
            return;
        }
    }
    factor = 1.0f;
}

namespace {
constexpr std::uint32_t ENTRIES_PER_PAGE = 12;

constexpr std::uint32_t ENTRY_COUNT_LIMIT = 0x7ffffff3;

constexpr std::size_t LABEL_BUFFER_SIZE = 0x100;

using QuickHelpEntries = std::vector<std::pair<std::string, std::string>>;
}

bool Play::quick_help_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        return false;
    }
    if (source->has_identifier("prevpage.button")) {
        show_quick_help_page(-1);
        return true;
    }
    if (!source->has_identifier("nextpage.button")) {
        return false;
    }
    show_quick_help_page(1);
    return true;
}

engine::gui::Window* Play::ensure_quick_help_window() {
    if (quick_help_window != nullptr) {
        return quick_help_window.get();
    }
    engine::IntrusivePointer<engine::RefObject> const callback{new engine::gui::ObjectEventCallbackMemberImpl<Play>(this, &Play::quick_help_event)};
    {
        engine::FilePath const path("base:data/gui/play/quickhelpwindow.xml");
        quick_help_window = engine::gui::load_window_file(path, callback.get(), nullptr);
    }
    {
        auto const previous_button = quick_help_window->find_button_view("prevpage.button");
        if (previous_button.get() != nullptr) {
            previous_button->flags &= ~static_cast<std::uint32_t>(engine::gui::ViewFlag::focusable);
        }
    }
    return quick_help_window.get();
}

void Play::show_quick_help_page(std::int32_t step) {
    auto* const window = ensure_quick_help_window();
    if (window == nullptr) {
        return;
    }
    std::string key_text;
    std::string press_text;
    QuickHelpEntries entries;
    std::string title;
    auto* const camera = nearest_script_camera.get();
    if (camera != nullptr && camera->view_active && !camera->hints.empty()) {
        entries.reserve(camera->hints.size());
        for (auto const& hint : camera->hints) {
            auto const* const command = settings()->command_list.find_command(static_cast<std::uint8_t>(hint.command_identifier));
            if (command == nullptr) {
                continue;
            }
            command->input_text(key_text, true);
            entries.emplace_back(key_text, hint.text);
        }
        title.assign("Quick Help");
        if (!camera->label.empty()) {
            title.append(" for ");
            title.append(camera->label.data(), camera->label.size());
        }
    } else {
        title.assign("Quick Help");
        auto const command_count = static_cast<std::int32_t>(settings()->command_list.commands.size());
        entries.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(command_count)));
        if (command_count >= 1) {
            auto const loop_count = static_cast<std::uint32_t>(settings()->command_list.commands.size());
            for (std::uint64_t index = 0; index != loop_count; ++index) {
                auto const& commands = settings()->command_list.commands;
                ASSERT_VECTOR_INDEX(index, commands.size());
                auto const& command = commands[index];
                command.input_text(key_text, true);
                entries.emplace_back(key_text, command.name);
            }
        }
    }
    ASSERT(entries.size() < ENTRY_COUNT_LIMIT);
    auto const page_count = (static_cast<std::uint32_t>(entries.size()) + (ENTRIES_PER_PAGE - 1)) / ENTRIES_PER_PAGE;
    auto const next_page = static_cast<std::uint32_t>(quick_help_page) + static_cast<std::uint32_t>(step);
    quick_help_page = static_cast<std::int32_t>(next_page);
    if (next_page >= page_count) {
        quick_help_page = -1;
        if (window_is_visible(window)) {
            window->hide();
        }
        return;
    }
    window->set_title(title);
    if (is_hidden_or_fading_out(window)) {
        window->show();
        window->fade = 0.85f;
        request_panel_cursor();
    }
    std::array<char, LABEL_BUFFER_SIZE> page_text;
    std::snprintf(page_text.data(), page_text.size(), "Page %d/%d", static_cast<std::int32_t>(quick_help_page + 1), static_cast<std::int32_t>(page_count));
    window->set_view_text("page.label", page_text.data());
    auto const* const cycle_command = settings()->command_list.find_command(static_cast<std::uint8_t>(PlayCommand::quick_help));
    if (cycle_command != nullptr) {
        cycle_command->input_text(key_text, true);
    }
    if (cycle_command == nullptr || key_text.empty()) {
        window->set_view_text("cyclepage.label", "");
    } else {
        press_text.assign("Press ");
        press_text.append(key_text.data(), key_text.size());
        press_text.append(" to cycle through pages");
        window->set_view_text_string("cyclepage.label", &press_text);
    }
    for (std::int32_t slot = 0; slot != static_cast<std::int32_t>(ENTRIES_PER_PAGE); ++slot) {
        auto const entry_index = static_cast<std::int64_t>(static_cast<std::int32_t>(quick_help_page * static_cast<std::int32_t>(ENTRIES_PER_PAGE) + slot));
        std::array<char, LABEL_BUFFER_SIZE> key_label;
        std::array<char, LABEL_BUFFER_SIZE> text_label;
        std::snprintf(key_label.data(), key_label.size(), "key%d.label", slot);
        std::snprintf(text_label.data(), text_label.size(), "text%d.label", slot);
        if (entries.size() > static_cast<std::uint64_t>(entry_index)) {
            window->set_view_text_string(key_label.data(), &entries[static_cast<std::size_t>(entry_index)].first);
            window->set_view_text_string(text_label.data(), &entries[static_cast<std::size_t>(entry_index)].second);
        } else {
            window->set_view_text(key_label.data(), "");
            window->set_view_text(text_label.data(), "");
        }
    }
}

void Play::mark_active_ride(std::int32_t selected) {
    auto const count = rides.size();
    for (std::size_t index = 0; index < count; ++index) {
        rides[index]->active = static_cast<std::int64_t>(index) == static_cast<std::int64_t>(selected);
    }
}

bool Play::select_ride(std::int32_t ride_index, std::int32_t train_index, std::int32_t car_index, std::int32_t seat_index) {
    if (((train_index | ride_index) | car_index | seat_index) < 0) {
        return false;
    }
    if (rides.size() <= static_cast<std::uint64_t>(static_cast<std::uint32_t>(ride_index))) {
        return false;
    }
    auto const previous = current_ride_index;
    current_ride_index = ride_index >= 0 ? ride_index : -1;
    if (current_ride_index != previous) {
        mark_active_ride(ride_index);
        if (window_is_visible(ride_list_panel.get())) {
            refresh_ride_list_window();
        }
        if (window_is_visible(ride_control_panel.get())) {
            refresh_ride_control_window();
        }
    }
    auto* const ride = rides[static_cast<std::size_t>(static_cast<std::uint32_t>(ride_index))].get();
    if (!ride->train_has_view_points(train_index)) {
        return false;
    }
    ride->select_train(train_index);
    if (ride->selected_train_view_point_car_count() <= car_index) {
        return false;
    }
    ride->select_car(car_index);
    if (static_cast<std::int32_t>(ride->selected_car_view_point_count()) <= seat_index) {
        return false;
    }
    ride->select_seat(seat_index);
    return true;
}

void Play::select_ride_of_coaster(NLCoaster* coaster) {
    std::size_t found = 0;
    auto const count = rides.size();
    for (; found < count; ++found) {
        if (rides[found]->coaster.get() == coaster) {
            break;
        }
    }
    if (found == count) {
        return;
    }
    auto const previous = current_ride_index;
    current_ride_index = static_cast<std::int32_t>(found);
    if (current_ride_index == previous) {
        return;
    }
    for (std::size_t index = 0; index < count; ++index) {
        rides[index]->active = index == found;
    }
    if (window_is_visible(ride_list_panel.get())) {
        refresh_ride_list_window();
    }
    if (window_is_visible(ride_control_panel.get())) {
        refresh_ride_control_window();
    }
}

void Play::switch_to_nearest_ride() {
    auto* const views = play_views_instance();
    if (views == nullptr) {
        return;
    }
    if (!views->is_fly_view() && !views->is_walk_view()) {
        return;
    }
    auto* const search = nearest_coaster_search.get();
    if (!search->finished_flag) {
        search->position = views->perspective_view.view_state.camera_position;
        search->finished_flag = true;
        search->enqueue(engine::BackgroundJobPriority::relaxed);
        return;
    }
    if (!std::atomic_ref(search->finished).load(std::memory_order_acquire)) {
        return;
    }
    search->finished_flag = false;
    auto const coaster = search->nearest_coaster;
    if (coaster == nullptr) {
        return;
    }
    select_ride_of_coaster(static_cast<NLCoaster*>(coaster.get()));
}

namespace {
constexpr std::array<std::uint32_t, 3> SCRIPT_UPDATE_INTERVALS = {1000, 2000, 0xffffffff};

constexpr std::array<std::uint64_t, 3> SCRIPT_PROFILING_COUNTS = {20, 50, 100};

constexpr std::uint64_t DEFAULT_SCRIPT_PROFILING_COUNT = 10;

constexpr double HUNDRED = 100.0;
}

std::string Play::thousands_text(std::int64_t value) {
    std::string text;
    engine::format_with_thousands_separators(value, &text);
    return text;
}

void Play::describe_label(engine::gui::LabelView& label, char const* text, char const* tooltip_text) {
    label.set_text(text);
    label.hover_highlight = true;
    label.set_tooltip(tooltip_text);
}

namespace {
std::int32_t rounded_hundredths(double value) {
    auto const scaled = value * HUNDRED;
    return static_cast<std::int32_t>(scaled + (!(scaled >= 0.0) ? -0x1.ffffffffffffcp-2 : 0.5));
}
}

void Play::set_g_force_field(engine::gui::View* field, double value, std::uint32_t color) {
    auto const text = engine::formatted_text("%.01f", static_cast<double>(rounded_hundredths(value)) / HUNDRED);
    field->set_string_value_checked(text.c_str());
    field->set_background_color(0xff000000u);
    field->set_foreground_color(color);
}

void Play::set_g_force_field_unavailable(engine::gui::View* field) {
    field->set_string_value_checked("n/a");
    field->set_background_color(0xff000000u);
    field->set_foreground_color(0xff808080u);
}

void Play::initialize_debug_panel(engine::gui::Window* window) {
    window->set_view_text("label0.label", "FPS:");
    window->set_view_text("label1.label", "Triangles:");
    window->set_view_text("label2.label", "Triangles/sec:");
    window->set_view_text("label3.label", "Transparent Polys");
    window->set_view_text("label4.label", "Occluder Polys");
    window->set_view_text("label5.label", "Draw Calls:");
    window->set_view_text("label6.label", "Texture Memory:");
    window->set_view_text("label7.label", "Geometry Memory:");
    window->set_view_text("label8.label", "Scripting Time:");
    window->set_view_text("label9.label", "Garbage Collector Time:");
    window->set_view_text("label10.label", "Update SCOs Time:");
    window->set_view_text("label11.label", "AV Streaming Time:");
    window->set_view_visible("label12.label", false);
    window->set_view_visible("value12.label", false);
    window->set_view_visible("label13.label", false);
    window->set_view_visible("value13.label", false);
    window->set_view_visible("label14.label", false);
    window->set_view_visible("value14.label", false);
    auto update_frequency = window->find_combo_box_view("spupdatefreq.combobox");
    if (update_frequency.get() != nullptr) {
        update_frequency->clear_items(false);
        update_frequency->add_item("High", false);
        update_frequency->add_item("Normal", false);
        update_frequency->add_item("Low", false);
        update_frequency->add_item("Pause", false);
        update_frequency->refresh_items();
    }
    update_frequency = window->find_combo_box_view("numscripts.combobox");
    if (update_frequency.get() != nullptr) {
        update_frequency->clear_items(false);
        update_frequency->add_item("10", false);
        update_frequency->add_item("20", false);
        update_frequency->add_item("50", false);
        update_frequency->add_item("100", false);
        update_frequency->refresh_items();
    }
}

void Play::update_script_profiling(engine::gui::Window* window) {
    std::int32_t selected = 0;
    window->get_view_integer("spupdatefreq.combobox", &selected);
    auto const interval_index = static_cast<std::uint32_t>(selected - 1);
    auto const interval = interval_index < 3 ? SCRIPT_UPDATE_INTERVALS[interval_index] : 0x1f4u;
    window->get_view_integer("numscripts.combobox", &selected);
    auto const count_index = static_cast<std::uint32_t>(selected - 1);
    auto const count = count_index < 3 ? SCRIPT_PROFILING_COUNTS[count_index] : DEFAULT_SCRIPT_PROFILING_COUNT;
    auto const now = frame_start_milliseconds;
    auto& last_update = TimeStatistics::instance()->script_profiling_update_milliseconds;
    if (now - last_update < interval) {
        return;
    }
    last_update = now;
    std::string report;
    engine::FilePath path;
    if (rendered_park != nullptr) {
        path.assign(rendered_park->file_path());
    }
    script_runner.profiling_report(&path, count, &report);
    window->set_view_string("scriptprofiling.textfield", report.c_str());
}

void Play::initialize_developer_panel(engine::gui::Window* window) {
    window->set_view_text("label0.label", "FPS:");
    window->set_view_text("label1.label", "Polys:");
    window->set_view_text("label2.label", "Polys/sec:");
    window->set_view_text("label3.label", "Draw Calls:");
    window->set_view_text("label4.label", "Chg VB/IB/VS:");
    window->set_view_text("label5.label", "Memory:");
    window->set_view_text("label6.label", "Nodes:");
    window->set_view_text("label7.label", "Tick Times:");
    window->set_view_text("label8.label", "Setup Time:");
    window->set_view_text("label9.label", "Chg Shdr/RS/FB:");
    window->set_view_text("label10.label", "DynBuf Dscrd/NoO:");
    window->set_view_text("label11.label", "Copy Indices:");
    window->set_view_text("label12.label", "Flush States Glob/Loc:");
    window->set_view_text("label13.label", "Debug Var:");
    window->set_view_text("label14.label", "TexBindChg:");
}

void Play::update_speed_field(engine::gui::Window* window, Ride* ride) {
    auto view = window->find_view("trainspeed.label");
    if (view.get() == nullptr) {
        return;
    }
    double velocity = 0;
    if (ride != nullptr && ride->train_velocity(&velocity)) {
        auto const converted = unit_system().get()->speed_to_unit(velocity);
        auto const* const unit_name = unit_system().get()->speed_unit_name();
        auto const speed = static_cast<float>(converted);
        auto const magnitude = std::fabs(speed);
        auto const* const format = magnitude < 100.0f ? "%.01f %s" : "%.3g %s";
        std::string text;
        engine::format_text(text, format, static_cast<double>(speed), unit_name);
        view->set_text(text.c_str());
        view->set_enabled(true);
        return;
    }
    view->set_text("n/a");
    view->set_enabled(false);
}

void Play::update_frames_per_second(engine::FrameStatistics const* statistics, bool first, bool second, bool third, float frames_per_second) {
    auto const rounded = static_cast<std::int32_t>(frames_per_second + (!(frames_per_second >= 0.0f) ? -0.49999988f : 0.5f));
    auto text = std::to_string(rounded);
    if (first) {
        simulation_panel->set_view_text_string("fpsvalue.label", &text);
    }
    if (second) {
        debug_panel->set_view_text_string("value0.label", &text);
    }
    if (third) {
        developer_panel->set_view_text_string("value0.label", &text);
    }
    if (!second && !third) {
        return;
    }
    auto const polygons_per_second = static_cast<double>(frames_per_second) * static_cast<double>(statistics->triangle_count);
    if (polygons_per_second > 2147483647.0) {
        engine::format_text(text, "%g", polygons_per_second);
    } else {
        engine::format_with_thousands_separators(static_cast<std::int64_t>(polygons_per_second), &text);
    }
    if (second) {
        debug_panel->set_view_text_string("value2.label", &text);
    }
    if (third) {
        developer_panel->set_view_text_string("value2.label", &text);
    }
}

void Play::update_debug_panel(engine::FrameStatistics const* statistics) {
    auto* const window = debug_panel.get();
    if (!debug_panel_labels_set) {
        debug_panel_labels_set = true;
        initialize_debug_panel(window);
    }
    update_script_profiling(window);
    std::string text;
    auto label = window->find_label_view("value1.label");
    if (label.get() != nullptr) {
        text = thousands_text(static_cast<std::int64_t>(std::min<std::uint64_t>(statistics->triangle_count, INT32_MAX)));
        describe_label(*label.get(), text.c_str(), "Drawn each frame");
    }
    label = window->find_label_view("value3.label");
    if (label.get() != nullptr) {
        text = thousands_text(static_cast<std::int64_t>(std::min<std::uint64_t>(statistics->transparent_polygon_count, INT32_MAX)));
        describe_label(*label.get(), text.c_str(), "Polygons having alpha blending that require special treatment (e.g. sorting and forward rendering) and may affect performance negativly");
    }
    label = window->find_label_view("value4.label");
    if (label.get() != nullptr) {
        text = thousands_text(static_cast<std::int64_t>(std::min<std::uint64_t>(statistics->occluder_polygon_totals[0], INT32_MAX)));
        describe_label(*label.get(), text.c_str(), "Polygons from manual occluder materials that may affect performance negativly when not used with special care");
    }
    engine::format_text(text, "%d", statistics->draw_call_count);
    window->set_view_text_string("value5.label", &text);
    label = window->find_label_view("value6.label");
    if (label.get() != nullptr) {
        text = thousands_text(statistics->texture_and_render_buffer_memory);
        text.append(" Bytes");
        describe_label(*label.get(), text.c_str(), "GPU memory required for texture data");
    }
    label = window->find_label_view("value7.label");
    if (label.get() != nullptr) {
        text = thousands_text(statistics->vertex_buffer_memory + statistics->index_buffer_memory);
        text.append(" Bytes");
        describe_label(*label.get(), text.c_str(), "GPU memory required for vertex and index data");
    }
    label = window->find_label_view("value8.label");
    if (label.get() != nullptr) {
        engine::format_text(text, "%d msec", static_cast<std::int32_t>(TimeStatistics::instance()->peak(7)));
        describe_label(*label.get(), text.c_str(), "Total NLVM scripting time required per frame");
    }
    label = window->find_label_view("value9.label");
    if (label.get() != nullptr) {
        engine::format_text(text, "%d msec", static_cast<std::int32_t>(TimeStatistics::instance()->peak(0xe)));
        describe_label(*label.get(), text.c_str(), "Total NLVM garbage collector time required per frame");
    }
    label = window->find_label_view("value10.label");
    if (label.get() != nullptr) {
        engine::format_text(text, "%d msec", static_cast<std::int32_t>(TimeStatistics::instance()->peak(0xb)));
        describe_label(*label.get(), text.c_str(), "Time required per frame for updating animated scene objects");
    }
    label = window->find_label_view("value11.label");
    if (label.get() != nullptr) {
        auto const peak = static_cast<std::int32_t>(TimeStatistics::instance()->peak(4));
        auto const average = TimeStatistics::instance()->average_milliseconds_at(4);
        auto const average_milliseconds = static_cast<double>(static_cast<float>(average * 0.001));
        engine::format_text(text, "Max: %d msec, Avg: %.01f msec / frame", peak / 1000, average_milliseconds);
        describe_label(*label.get(), text.c_str(), "Time required for decoding audio and video streams");
    }
}

void Play::update_developer_panel(engine::FrameStatistics const* statistics) {
    auto* const window = developer_panel.get();
    if (!developer_panel_labels_set) {
        developer_panel_labels_set = true;
        initialize_developer_panel(window);
    }
    std::string text = thousands_text(static_cast<std::int64_t>(std::min<std::uint64_t>(statistics->triangle_count, INT32_MAX)));
    window->set_view_text_string("value1.label", &text);
    engine::format_text(text, "%d / Frame", statistics->draw_call_count);
    window->set_view_text_string("value3.label", &text);
    auto label = window->find_label_view("value7.label");
    if (label.get() != nullptr) {
        auto* const time_statistics_object = TimeStatistics::instance();
        auto const peak_0 = time_statistics_object->peak(0);
        auto const peak_1 = time_statistics_object->peak(1);
        auto const peak_2 = time_statistics_object->peak(2);
        auto const peak_5 = time_statistics_object->peak(5);
        auto const peak_6 = time_statistics_object->peak(6);
        auto const peak_8 = time_statistics_object->peak(8);
        auto const peak_10 = time_statistics_object->peak(10);
        auto const peak_7 = time_statistics_object->peak(7);
        auto const peak_11 = time_statistics_object->peak(11);
        auto const peak_12 = time_statistics_object->peak(12);
        auto const peak_14 = time_statistics_object->peak(14);
        engine::format_text(text, "%d %d %d %d %d %d %d %d %d %d %d", static_cast<std::int32_t>(peak_0), static_cast<std::int32_t>(peak_1),
                          static_cast<std::int32_t>(peak_2), static_cast<std::int32_t>(peak_5), static_cast<std::int32_t>(peak_6),
                          static_cast<std::int32_t>(peak_8), static_cast<std::int32_t>(peak_10), static_cast<std::int32_t>(peak_7),
                          static_cast<std::int32_t>(peak_11), static_cast<std::int32_t>(peak_12), static_cast<std::int32_t>(peak_14));
        describe_label(*label.get(), text.c_str(), "PrePaintPreSync  Sync  PrePaintTakeTime  Entities  Simulate  VRWaitFrame  UpdateCoaster  Scripts  UpdateSCO  FlushReintegrate  GC");
    }
    label = window->find_label_view("value8.label");
    if (label.get() != nullptr) {
        auto* const time_statistics_object = TimeStatistics::instance();
        auto const peak_9 = time_statistics_object->peak(9);
        auto const peak_13 = time_statistics_object->peak(13);
        auto const peak_3 = time_statistics_object->peak(3);
        engine::format_text(text, "%d %d %d", static_cast<std::int32_t>(peak_9), static_cast<std::int32_t>(peak_13), static_cast<std::int32_t>(peak_3));
        describe_label(*label.get(), text.c_str(), "SetupRender  UpdateRenderObjects  VideoStreams");
    }
    engine::format_text(text, "%d/%d/%d", statistics->array_buffer_bind_count, statistics->element_buffer_bind_count,
                      statistics->vertex_array_bind_count);
    window->set_view_text_string("value4.label", &text);
    label = window->find_label_view("value5.label");
    if (label.get() != nullptr) {
        text.clear();
        text.append(thousands_text(statistics->texture_and_render_buffer_memory));
        text.append("  ");
        text.append(thousands_text(statistics->vertex_buffer_memory));
        text.append("  ");
        text.append(thousands_text(statistics->index_buffer_memory));
        text.append("  ");
        text.append(thousands_text(static_cast<std::int64_t>(statistics->temp_memory)));
        describe_label(*label.get(), text.c_str(), "TextureMemory  VertexBuffer  IndexBuffer  TempMemory");
    }
    engine::format_text(text, "%d", statistics->octree_node_count);
    window->set_view_text_string("value6.label", &text);
    engine::format_text(text, "%d/%d/%d", statistics->program_switch_count, statistics->render_state_reset_count,
                      statistics->framebuffer_bind_count);
    window->set_view_text_string("value9.label", &text);
    engine::format_text(text, "%d/%d", statistics->dynamic_buffer_discard_count, statistics->dynamic_buffer_no_orphan_count);
    window->set_view_text_string("value10.label", &text);
    engine::format_text(text, "%zu", statistics->copied_index_count);
    window->set_view_text_string("value11.label", &text);
    engine::format_text(text, "%d/%d", statistics->global_state_flush_count, statistics->local_state_flush_count);
    window->set_view_text_string("value12.label", &text);
    engine::format_text(text, "%d", engine::debug_variable());
    window->set_view_text_string("value13.label", &text);
    engine::format_text(text, "%d", statistics->texture_bind_count);
    window->set_view_text_string("value14.label", &text);
    window->set_view_numeric("hdrcontrol.slider", static_cast<double>(engine::exposure()));
    window->set_view_boolean("autohdriris.checkbox", engine::automatic_exposure_iris());
    for (std::int32_t index = 0; index < 8; ++index) {
        std::array<char, 100> name;
        std::snprintf(name.data(), name.size(), "test%d.label", index);
        engine::format_text(text, "%g", engine::engine_test_parameter(index));
        window->set_view_text_string(name.data(), &text);
    }
}

void Play::update_ride_window(engine::TimeService const* time_service) {
    auto* const window = simulation_panel.get();
    Ride* ride = nullptr;
    if (current_ride_index >= 0 && static_cast<std::uint64_t>(current_ride_index) < rides.size()) {
        ride = rides[current_ride_index].get();
    }
    update_speed_field(window, ride);
    std::string text;
    auto const described = ride != nullptr && ride->describe_selection(&text);
    if (described) {
        window->set_view_text_string("currentcoaster.label", &text);
        window->set_view_enabled("currentcoaster.label", true);
    } else {
        window->set_view_text("currentcoaster.label", "none");
        window->set_view_enabled("currentcoaster.label", false);
    }
    engine::Vector4<double> force;
    if (ride != nullptr && ride->g_force(force)) {
        auto lateral = window->find_view("latgforce.textfield");
        if (lateral.get() != nullptr) {
            set_g_force_field(lateral.get(), force.x, lateral_g_force_color(force.x));
        }
        auto vertical = window->find_view("vertgforce.textfield");
        if (vertical.get() != nullptr) {
            set_g_force_field(vertical.get(), force.y, vertical_g_force_color(force.y));
        }
        auto longitudinal = window->find_view("longgforce.textfield");
        if (longitudinal.get() != nullptr) {
            set_g_force_field(longitudinal.get(), force.z, vertical_g_force_color(std::fabs(force.z)));
        }
        auto acceleration = window->find_view("trainacc.label");
        if (acceleration.get() != nullptr) {
            auto const converted = unit_system().get()->acceleration_to_unit(units::acceleration(force.w));
            auto const* const unit_name = unit_system().get()->acceleration_unit_name();
            engine::format_text(text, "%.01f %s", converted, unit_name);
            acceleration->set_text(text.c_str());
            acceleration->set_enabled(true);
        }
    } else {
        auto lateral = window->find_view("latgforce.textfield");
        if (lateral.get() != nullptr) {
            set_g_force_field_unavailable(lateral.get());
        }
        auto vertical = window->find_view("vertgforce.textfield");
        if (vertical.get() != nullptr) {
            set_g_force_field_unavailable(vertical.get());
        }
        auto longitudinal = window->find_view("longgforce.textfield");
        if (longitudinal.get() != nullptr) {
            set_g_force_field_unavailable(longitudinal.get());
        }
        auto acceleration = window->find_view("trainacc.label");
        if (acceleration.get() != nullptr) {
            acceleration->set_text("n/a");
            acceleration->set_enabled(false);
        }
    }
    window->set_view_boolean("pause.checkbox", paused);
    engine::format_text(text, "x%g", static_cast<double>(time_service->time_factor));
    window->set_view_text_string("simspeed.label", &text);
}

void Play::update_statistics_windows(engine::FrameStatistics const* statistics, engine::TimeService const* time_service, bool first, bool second,
                                       bool third) {
    TimeStatistics::instance()->set_frame(0xe, statistics->garbage_collection_milliseconds);
    TimeStatistics::instance()->set_frame(4, statistics->sound_update_microseconds);
    auto* const statistics_object = TimeStatistics::instance();
    auto const elapsed = statistics_object->report_elapsed_milliseconds;
    auto const counter = statistics_object->frame_count + 1;
    statistics_object->frame_count = counter;
    if (elapsed != 0) {
        statistics_object->average(counter);
        auto const frames_per_second = static_cast<float>(counter) * 1000.0f / static_cast<float>(elapsed);
        update_frames_per_second(statistics, first, second, third, frames_per_second);
        TimeStatistics::instance()->frame_count = 0;
    }
    if (second) {
        update_debug_panel(statistics);
    }
    if (third) {
        update_developer_panel(statistics);
    }
    if (first) {
        update_ride_window(time_service);
    }
    if (third) {
        auto* const window = developer_panel.get();
        if (window->repaint_needed || window->partial_repaint) {
            window->content_changed = true;
        }
    }
    if (elapsed != 0) {
        TimeStatistics::instance()->clear_peaks();
    }
}

void Play::disable_text_field_focus(engine::gui::Window* window, char const* identifier) {
    auto field = window->find_text_field_view(identifier);
    if (field.get() != nullptr) {
        field->set_focus_impossible(true);
    }
}

void Play::set_paused(bool paused) {
    if (this->paused == paused) {
        return;
    }
    this->paused = paused;
    engine::engine_time().paused = paused;
    if (!attraction_mode()) {
        MainCommandQueue::instance()->post_message_format("Pause %s", paused ? "On" : "Off");
    }
    for (auto const& ride : rides) {
        ride->set_paused(this->paused);
    }
}

bool Play::simulation_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        if (source->has_identifier("simfaster.button")) {
            increase_simulation_speed();
            return true;
        }
        if (!source->has_identifier("simslower.button")) {
            return false;
        }
        decrease_simulation_speed();
        return true;
    }
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        return false;
    }
    if (!source->has_identifier("pause.checkbox")) {
        return false;
    }
    set_paused(data->argument != 0);
    return true;
}

engine::gui::Window* Play::simulation_panel_window() {
    if (simulation_panel != nullptr) {
        return simulation_panel.get();
    }
    engine::IntrusivePointer<engine::RefObject> const callback{new engine::gui::ObjectEventCallbackMemberImpl<Play>(this, &Play::simulation_panel_event)};
    {
        engine::FilePath const path("base:data/gui/play/simwindow.xml");
        simulation_panel = engine::gui::load_window_file(path, callback.get(), nullptr);
    }
    disable_text_field_focus(simulation_panel.get(), "vertgforce.textfield");
    disable_text_field_focus(simulation_panel.get(), "latgforce.textfield");
    disable_text_field_focus(simulation_panel.get(), "longgforce.textfield");
    return simulation_panel.get();
}

void Play::reset_ride_from_panel(NLCoaster* coaster, Ride* ride) {
    engine::JobState job;
    coaster->update_mutex.lock();
    coaster->restart_scripts(&job, &script_runner);
    coaster->update_mutex.unlock();
    ride->reset_view();
}

NLCoaster* Play::find_coaster(std::uint32_t index) const {
    auto const& coasters = park->coasters;
    auto const count = coasters.size();
    if (static_cast<std::int32_t>(index) >= static_cast<std::int32_t>(count)) {
        return nullptr;
    }
    ASSERT_VECTOR_INDEX(index, count);
    return coasters[index].get();
}
}
