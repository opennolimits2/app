#include "nolimits/ride_control.hpp"

#include "engine/job_state.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"
#include "nolimits/base_two_state_switch_ride_control.hpp"
#include "nolimits/block_indicator_control.hpp"
#include "nolimits/block_manual_advance_backward_control.hpp"
#include "nolimits/block_manual_advance_forward_control.hpp"
#include "nolimits/block_ride_control.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/control_panel_layout.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_operation_mode_control.hpp"
#include "nolimits/play.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/ride_control_button.hpp"
#include "nolimits/ride_control_lamp.hpp"
#include "nolimits/ride_control_lamp_button.hpp"
#include "nolimits/station.hpp"
#include "nolimits/station_dispatch_ride_control.hpp"
#include "nolimits/station_flyer_car_ride_control.hpp"
#include "nolimits/station_gates_ride_control.hpp"
#include "nolimits/station_harness_ride_control.hpp"
#include "nolimits/station_platform_ride_control.hpp"
#include "nolimits/train.hpp"
#include "nolimits/train_flyer_car_ride_control.hpp"
#include "nolimits/train_harness_ride_control.hpp"
#include "nolimits/train_lash_ride_control.hpp"
#include "nolimits/train_ride_control.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace nolimits {
void replace_control_view(engine::gui::Window* window, char const* identifier, engine::RefObject* const* view) {
    auto const replacement = engine::IntrusivePointer<engine::RefObject>::retained(*view);
    auto* const replacement_view = replacement.get();
    window->replace_view(identifier, &replacement_view, false, false, true);
}

namespace {

std::unique_ptr<std::string> take_event_string(PlayEventList* list) {
    auto& free_strings = list->free_strings;
    if (free_strings.empty()) {
        return std::make_unique<std::string>();
    }
    auto text = std::move(free_strings.back());
    free_strings.pop_back();
    text->clear();
    return text;
}

void return_event_string(PlayEventList* list, std::unique_ptr<std::string> text) {
    list->free_strings.push_back(std::move(text));
}

bool blink_phase(std::uint32_t time) {
    return ((time >> 9) & 1) != 0;
}
}

namespace {

template <typename Control>
void update_station_buttons(Control& control, std::uint32_t time, bool first_enabled, bool first_active, bool second_enabled,
                            bool second_active) {
    control.first_button.apply_station_state(first_enabled, first_active);
    control.second_button.apply_station_state(second_enabled, second_active);
    control.first_button.update(time);
    control.second_button.update(time);
}

template <typename Control>
void request_station_state(Control& control, StationRequest request) {
    const_cast<StationStateMachine*>(control.station)->apply_request(request);
}

template <typename Control>
void press_station_buttons(Control& control, std::int32_t button, StationRequest first, StationRequest second) {
    if (button == 0) {
        request_station_state(control, first);
        return;
    }
    if (button != 1) {
        return;
    }
    request_station_state(control, second);
}

template <typename Control>
void update_train_lamp_control(Control& control, std::uint32_t time, bool lit) {
    auto const* reason = control.train->owner_coaster->full_manual_blocker();
    auto const allowed = reason == nullptr;
    auto& lamp_button = control.lamp_button;
    lamp_button.button.enable(allowed, reason);
    lamp_button.button.set_blinking(allowed);
    lamp_button.set_lit(lit);
    lamp_button.update(time);
}
}

void RideControlButton::update(std::uint32_t time) {
    auto press_glow = false;
    if (press_flashing) {
        if (time - press_flash_start < 201) {
            press_glow = true;
        } else {
            press_flashing = false;
        }
    }
    auto flash_glow = false;
    if (glow_flashing) {
        if (time - glow_flash_start <= glow_flash_duration) {
            flash_glow = true;
        } else {
            glow_flashing = false;
        }
    }
    if (blinking) {
        blink_lit = blink_phase(time);
    }
    if (view == nullptr) {
        return;
    }
    show_image(view.get(), lit || press_glow, flash_glow || glowing || blink_lit);
}

void RideControlLampButton::update(std::uint32_t time) {
    button.update(time);
    if (blinking) {
        blink_lit = blink_phase(time);
    }
    if (lamp_view == nullptr) {
        return;
    }
    if (blink_lit) {
        lamp_view->set_boolean_value(true);
        return;
    }
    lamp_view->set_boolean_value(lit);
}

void RideControlLamp::update(std::uint32_t time) {
    if (blinking) {
        blink_lit = blink_phase(time);
    }
    if (lamp_view == nullptr) {
        return;
    }
    if (blink_lit) {
        lamp_view->set_boolean_value(true);
        return;
    }
    lamp_view->set_boolean_value(lit);
}

void RideControl::build_window_views(engine::JobState*, engine::gui::Window*, std::size_t, engine::RefObject*, engine::RefObject*) {}

void RideControl::build_views(engine::JobState*, engine::gui::View*, ControlPanelLayout const*, std::int32_t, std::int32_t*, std::size_t,
                                engine::RefObject*, engine::gui::BitmapLoader*) {}

void RideControl::update(std::uint32_t, PlayEventList**) {}

void RideControl::button_pressed(std::int32_t) {}

void RideControl::value_changed(std::int32_t, double) {}

bool RideControl::control_enabled(std::string*) {
    return true;
}

void BaseTwoStateSwitchRideControl::update(std::uint32_t, PlayEventList** events) {
    auto* const list = *events;
    auto text = take_event_string(list);
    try {
        auto const enabled = control_enabled(text.get());
        auto const value = control_value();
        auto const* const reason = text->empty() ? nullptr : text->c_str();
        if (switch_view != nullptr) {
            switch_view->set_enabled(enabled);
            if (reason != nullptr) {
                switch_view->set_disabled_message(reason);
            }
            if (switch_view != nullptr) {
                switch_view->set_boolean_value(value != 0);
            }
        }
    } catch (...) {
        return_event_string(list, std::move(text));
        throw;
    }
    return_event_string(list, std::move(text));
}

void StationDispatchRideControl::button_pressed(std::int32_t button) {
    if (static_cast<std::uint32_t>(button) > 1) {
        return;
    }
    request_station_state(*this, StationRequest::dispatch);
    first_button.flash_pressed();
    second_button.flash_pressed();
}

void TrainLashRideControl::update(std::uint32_t time, PlayEventList**) {
    update_train_lamp_control(*this, time, train->lashed_to_track);
}

void TrainHarnessRideControl::update(std::uint32_t time, PlayEventList**) {
    auto const* current = train;
    auto const closed = current->harness_position == 0.0f && current->harness_motion != HarnessMotion::opening;
    update_train_lamp_control(*this, time, closed);
}

void TrainFlyerCarRideControl::update(std::uint32_t time, PlayEventList**) {
    update_train_lamp_control(*this, time, train->flyer_position == 1.0f);
}

void StationGatesRideControl::update(std::uint32_t time, PlayEventList**) {
    auto const* const state = station;
    auto const first_enabled = state->control_state(StationControlQuery::gates_open_enabled);
    auto const first_active = state->control_state(StationControlQuery::gates_open_active);
    auto const second_enabled = state->control_state(StationControlQuery::gates_close_enabled);
    auto const second_active = state->control_state(StationControlQuery::gates_close_active);
    update_station_buttons(*this, time, first_enabled, first_active, second_enabled, second_active);
}

void StationGatesRideControl::button_pressed(std::int32_t button) {
    press_station_buttons(*this, button, StationRequest::open_gates, StationRequest::close_gates);
}

void StationHarnessRideControl::update(std::uint32_t time, PlayEventList**) {
    auto const* const state = station;
    auto const first_enabled = state->control_state(StationControlQuery::harness_open_enabled);
    auto const first_active = state->control_state(StationControlQuery::harness_open_active);
    auto const second_enabled = state->control_state(StationControlQuery::harness_close_enabled);
    auto const second_active = state->control_state(StationControlQuery::harness_close_active);
    update_station_buttons(*this, time, first_enabled, first_active, second_enabled, second_active);
}

void StationHarnessRideControl::button_pressed(std::int32_t button) {
    if (button == 1) {
        request_station_state(*this, StationRequest::close_harness);
        second_button.flash_pressed();
        return;
    }
    if (button != 0) {
        return;
    }
    request_station_state(*this, StationRequest::open_harness);
    first_button.flash_pressed();
}

void StationPlatformRideControl::update(std::uint32_t time, PlayEventList**) {
    auto const* const state = station;
    auto const first_enabled = state->control_state(StationControlQuery::platform_engage_enabled);
    auto const first_active = state->control_state(StationControlQuery::platform_engage_active);
    auto const second_enabled = state->control_state(StationControlQuery::platform_disengage_enabled);
    auto const second_active = state->control_state(StationControlQuery::platform_disengage_active);
    update_station_buttons(*this, time, first_enabled, first_active, second_enabled, second_active);
}

void StationPlatformRideControl::button_pressed(std::int32_t button) {
    press_station_buttons(*this, button, StationRequest::engage_platform, StationRequest::disengage_platform);
}

void StationFlyerCarRideControl::update(std::uint32_t time, PlayEventList**) {
    auto const* const state = station;
    auto const first_enabled = state->control_state(StationControlQuery::flyer_car_unlock_enabled);
    auto const second_enabled = state->control_state(StationControlQuery::flyer_car_lock_enabled);
    auto const first_active = state->control_state(StationControlQuery::flyer_car_unlock_active);
    auto const second_active = state->control_state(StationControlQuery::flyer_car_lock_active);
    update_station_buttons(*this, time, first_enabled, first_active, second_enabled, second_active);
}

void StationFlyerCarRideControl::button_pressed(std::int32_t button) {
    press_station_buttons(*this, button, StationRequest::unlock_flyer_car, StationRequest::lock_flyer_car);
}

void BlockIndicatorControl::update(std::uint32_t time, PlayEventList** events) {
    auto const train_count = node->train_count;
    auto* const list = *events;
    auto text_buffer = take_event_string(list);
    std::unique_ptr<std::string> scratch_buffer;
    try {
        scratch_buffer = take_event_string(list);
        auto& text = *text_buffer;
        auto& scratch = *scratch_buffer;
        std::uint32_t color = 0;
        if (train_count == 0) {
            text.assign("FREE");
            color = 0xff00ff00u;
        } else {
            if (train_count == 1) {
                text.assign("OCCUPIED");
                color = 0xff0080ffu;
            } else {
                text.assign("MULTIPLE TRAINS");
                color = 0xff0000ffu;
            }
            text.append(" (");
            std::int32_t index = 0;
            do {
                engine::format_text(scratch, "T%d", node->train_index(index) + 1);
                text.append(scratch.data(), scratch.size());
                if (index < train_count - 1) {
                    text.append(", ");
                }
                ++index;
            } while (train_count != index);
            text.push_back(')');
        }
        auto lamp_state = LampState::off;
        node->describe_state(&scratch, &lamp_state);
        text.append(" (");
        if (scratch.empty()) {
            text.append("n/a");
        } else {
            text.append(scratch.data(), scratch.size());
        }
        text.push_back(')');
        if (value_view != nullptr) {
            value_view->set_string_value_checked(text.c_str());
            if (value_view != nullptr) {
                value_view->set_foreground_color(color);
            }
        }
        lamp.set_lit(lamp_state == LampState::lit);
        lamp.set_blinking(lamp_state == LampState::blinking);
        lamp.update(time);
    } catch (...) {
        if (scratch_buffer != nullptr) {
            return_event_string(list, std::move(scratch_buffer));
        }
        return_event_string(list, std::move(text_buffer));
        throw;
    }
    return_event_string(list, std::move(scratch_buffer));
    return_event_string(list, std::move(text_buffer));
}

void MainOperationModeControl::update(std::uint32_t time, PlayEventList** events) {
    auto* const list = *events;
    auto text_buffer = take_event_string(list);
    try {
        auto& text = *text_buffer;
        auto const running = coaster != nullptr && coaster->running;
        bool first_active = false;
        bool first_gate = true;
        bool second_active = false;
        bool second_gate = true;
        bool third_active = false;
        bool third_gate = true;
        std::int32_t shift = -1;
        if (manual_block_mode_supported) {
            auto const offset = running ? static_cast<std::uint32_t>(coaster->block_mode) - 1u : 0xffffffffu;
            if (offset < 3) {
                first_active = offset == 0;
                first_gate = offset != 0;
                second_active = (offset & 1) != 0;
                second_gate = (offset & 1) == 0;
                third_active = offset == 2;
                third_gate = offset < 2;
            }
        } else {
            if (running) {
                auto const mode = coaster->block_mode;
                shift = mode == BlockMode::automatic ? 0 : (mode == BlockMode::full_manual ? 1 : -1);
            }
            first_active = shift == 0;
            first_gate = shift != 0;
            second_active = shift == 1;
            second_gate = shift != 1;
        }
        auto const first_enabled = coaster->can_set_block_mode(&text, false, true);
        first_button.apply_mode(first_enabled, text, first_active, first_gate);
        auto const second_enabled =
            manual_block_mode_supported ? coaster->can_set_block_mode(&text, true, true) : coaster->can_set_full_manual_mode(&text, true);
        second_button.apply_mode(second_enabled, text, second_active, second_gate);
        if (manual_block_mode_supported) {
            auto const third_enabled = coaster->can_set_full_manual_mode(&text, true);
            third_button.apply_mode(third_enabled, text, third_active, third_gate);
        }
        first_button.update(time);
        second_button.update(time);
        third_button.update(time);
    } catch (...) {
        return_event_string(list, std::move(text_buffer));
        throw;
    }
    return_event_string(list, std::move(text_buffer));
}

namespace {

template <typename Control>
void update_manual_advance(Control& control, std::uint32_t time, std::int32_t kind) {
    auto const available = control.node->control_state(kind);
    auto& button = control.button;
    if (button.view != nullptr) {
        button.view->set_enabled(available != 0);
    }
    button.set_blinking(available != 0);
    button.update(time);
}

template <typename Control>
void press_manual_advance(Control& control, std::int32_t button, std::int32_t kind) {
    if (button != 0) {
        return;
    }
    control.node->control_state(kind);
    control.button.flash_pressed();
}
}

void BlockManualAdvanceForwardControl::update(std::uint32_t time, PlayEventList**) {
    update_manual_advance(*this, time, 1);
}

void BlockManualAdvanceForwardControl::button_pressed(std::int32_t button) {
    press_manual_advance(*this, button, 2);
}

void BlockManualAdvanceBackwardControl::update(std::uint32_t time, PlayEventList**) {
    update_manual_advance(*this, time, 4);
}

void BlockManualAdvanceBackwardControl::button_pressed(std::int32_t button) {
    press_manual_advance(*this, button, 5);
}
}
