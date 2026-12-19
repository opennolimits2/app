#include "nolimits/shuttle_section_entry.hpp"

#include "nolimits/block_system.hpp"
#include "nolimits/device.hpp"
#include "nolimits/lift_device.hpp"
#include "nolimits/section.hpp"
#include "nolimits/section_control.hpp"
#include "nolimits/train.hpp"

#include <cmath>

namespace nolimits {
namespace {
constexpr double NEARLY_STANDING_VELOCITY = 0.001;

constexpr double LIFT_COUPLING_DISTANCE = 1.2;

void run_transport_with_open_brake(NLSection* section, double speed) {
    section->transport_command = TransportCommand::run_while_brake_open;
    section->transport_speed = speed;
    section->transport_acceleration = section->settings.transport_acceleration;
    section->transport_deceleration = section->settings.transport_deceleration;
}

void drive_by_brake_speed(NLSection* section, double speed) {
    if (speed == 0.0) {
        section->transport_command = TransportCommand::off;
        return;
    }
    run_transport_with_open_brake(section, speed);
}

void set_lift_disengaged(NLSection* section, bool disengaged) {
    if (section->lift != nullptr) {
        section->lift->disengaged = disengaged;
    }
}

void command_lift(NLSection* section, LiftCommand command) {
    section->lift_command = command;
    section->coupled_lift = nullptr;
    set_lift_disengaged(section, false);
}

double lift_stop_margin(NLSection const* section) {
    return std::fabs(section->settings.lift_speed) *0.1 + 2.0;
}
}

void ShuttleSectionEntry::update_brake(float time_step) {
    auto* const section_pointer = section;
    auto const* const section_train = train != nullptr ? section_pointer->train_entry(train) : nullptr;
    section_pointer->brake_command = BrakeCommand::open;
    auto const waits = section_pointer->settings.complete_stop && section_pointer->settings.wait_time > 0.0;
    auto const stop_transport = [&] { section_pointer->transport_command = TransportCommand::off; };
    auto const drive_positive = [&] { drive_by_brake_speed(section_pointer, section_pointer->settings.transport_speed); };
    auto const drive_negative = [&] { drive_by_brake_speed(section_pointer, -section_pointer->settings.transport_speed); };
    auto const trim_and_drive_negative = [&] {
        section_pointer->brake_command = BrakeCommand::trim;
        drive_negative();
    };
    auto const trim_and_drive_positive = [&] {
        section_pointer->brake_command = BrakeCommand::trim;
        drive_positive();
    };
    auto const close_brake_and_hold = [&] {
        section_pointer->brake_command = BrakeCommand::closed;
        state = ShuttleEntryState::brake_closed;
        state_time = 0;
        stop_transport();
    };
    auto const reference_distance = [&] {
        return section_pointer->brake_position_at_center ? section_train->center_distance : section_train->front_distance;
    };
    auto const is_brake = section_pointer->settings.type == SectionType::brake;
    switch (state) {
    case ShuttleEntryState::brake_closed:
        if (section_train == nullptr) {
            state = ShuttleEntryState::idle;
            stop_transport();
            return;
        }
        section_pointer->brake_command = BrakeCommand::closed;
        state_time = state_time + time_step;
        if (!(section_pointer->settings.wait_time <= static_cast<double>(state_time))) {
            stop_transport();
            return;
        }
        state = ShuttleEntryState::brake_trimming;
        stop_transport();
        return;
    case ShuttleEntryState::brake_trimming:
        if (section_train == nullptr) {
            state = ShuttleEntryState::idle;
            stop_transport();
            return;
        }
        if (follows_station) {
            if (is_brake && reference_distance() >= section_pointer->brake_position) {
                trim_and_drive_negative();
                return;
            }
            drive_positive();
            return;
        }
        if (!is_brake || !(reference_distance() < section_pointer->brake_position)) {
            drive_negative();
            return;
        }
        trim_and_drive_positive();
        return;
    case ShuttleEntryState::idle:
        if (section_train == nullptr) {
            stop_transport();
            return;
        }
        if (follows_station) {
            if (!is_brake || !(reference_distance() >= section_pointer->brake_position)) {
                drive_positive();
                return;
            }
            if (waits && section_train->train->velocity < NEARLY_STANDING_VELOCITY) {
                close_brake_and_hold();
                return;
            }
            trim_and_drive_negative();
            return;
        }
        if (!is_brake || !(reference_distance() < section_pointer->brake_position)) {
            drive_negative();
            return;
        }
        if (waits && section_train->train->velocity > NEARLY_STANDING_VELOCITY) {
            close_brake_and_hold();
            return;
        }
        trim_and_drive_positive();
        return;
    default:
        stop_transport();
        return;
    }
}

void ShuttleSectionEntry::update_lift() {
    auto* const section_pointer = section;
    auto const* const section_train = train != nullptr ? section_pointer->train_entry(train) : nullptr;
    auto const follows = follows_station;
    switch (state) {
    case ShuttleEntryState::lift_released:
        command_lift(section_pointer, LiftCommand::backward);
        if (section_train != nullptr) {
            state = ShuttleEntryState::lift_driving_backward;
        }
        return;
    case ShuttleEntryState::lift_driving_backward:
        command_lift(section_pointer, LiftCommand::backward);
        if (section_train == nullptr) {
            state = ShuttleEntryState::idle;
            return;
        }
        if (follows || !marked) {
            return;
        }
        if (!(section_train->rear_distance <= lift_stop_margin(section_pointer))) {
            return;
        }
        state = ShuttleEntryState::lift_stopped;
        return;
    case ShuttleEntryState::lift_released_forward:
        command_lift(section_pointer, LiftCommand::forward);
        if (section_train != nullptr) {
            state = ShuttleEntryState::lift_driving_forward;
        }
        return;
    case ShuttleEntryState::lift_driving_forward:
        command_lift(section_pointer, LiftCommand::forward);
        if (section_train == nullptr) {
            state = ShuttleEntryState::idle;
            return;
        }
        if (!follows || !marked) {
            return;
        }
        if (!(section_train->front_distance >= section_pointer->length - lift_stop_margin(section_pointer))) {
            return;
        }
        state = ShuttleEntryState::lift_stopped;
        return;
    case ShuttleEntryState::lift_stopped:
        open_brakes(section_pointer);
        set_lift_disengaged(section_pointer, true);
        if (section_train != nullptr) {
            return;
        }
        state = section_pointer->settings.shuttle_gentle_second_pass ?ShuttleEntryState::lift_holding : ShuttleEntryState::lift_parked;
        return;
    case ShuttleEntryState::lift_holding:
        set_lift_disengaged(section_pointer, false);
        if (section_train == nullptr) {
            open_brakes(section_pointer);
            return;
        }
        section_pointer->lift_command = follows ? LiftCommand::forward : LiftCommand::backward;
        section_pointer->coupled_lift = nullptr;
        if (!(std::fabs(section_train->train->speed - section_pointer->settings.lift_speed) <= 0.01)) {
            return;
        }
        state = ShuttleEntryState::lift_coupling;
        state_time = static_cast<float>(section_train->center_distance);
        return;
    case ShuttleEntryState::lift_coupling: {
        if (section_train == nullptr) {
            command_lift(section_pointer, follows ? LiftCommand::forward : LiftCommand::backward);
            state = ShuttleEntryState::lift_parked;
            return;
        }
        auto const travelled = section_train->center_distance - static_cast<double>(state_time);
        if (follows) {
            if (travelled >= LIFT_COUPLING_DISTANCE) {
                state = ShuttleEntryState::lift_pulling;
            }
            command_lift(section_pointer, LiftCommand::forward);
            return;
        }
        if (travelled <= -LIFT_COUPLING_DISTANCE) {
            state = ShuttleEntryState::lift_pulling;
        }
        command_lift(section_pointer, LiftCommand::backward);
        return;
    }
    case ShuttleEntryState::lift_pulling:
        command_lift(section_pointer, follows ? LiftCommand::backward : LiftCommand::forward);
        if (section_train == nullptr) {
            state = ShuttleEntryState::lift_parked;
        }
        return;
    case ShuttleEntryState::lift_parked:
        open_brakes(section_pointer);
        set_lift_disengaged(section_pointer, true);
        return;
    default:
        open_brakes(section_pointer);
        set_lift_disengaged(section_pointer, false);
        if (section_train == nullptr) {
            return;
        }
        state = section_train->train->velocity >= 0 ? ShuttleEntryState::lift_driving_forward : ShuttleEntryState::lift_driving_backward;
        return;
    }
}
}
