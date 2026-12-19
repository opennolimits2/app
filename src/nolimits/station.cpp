#include "nolimits/station.hpp"

#include "nolimits/brake_device.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/config.hpp"
#include "nolimits/device.hpp"
#include "nolimits/lift_device.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/park.hpp"
#include "nolimits/random_normal.hpp"
#include "nolimits/section.hpp"
#include "nolimits/section_control.hpp"
#include "nolimits/station_gates_device.hpp"
#include "nolimits/station_platform_device.hpp"
#include "nolimits/station_seat_locker_device.hpp"
#include "nolimits/switchable_device.hpp"
#include "nolimits/train.hpp"
#include "nolimits/transport_device.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
namespace {

constexpr double CENTERING_SPEED_MEDIUM = 5.0 / 9.0;
constexpr double CENTERING_SPEED_FAST = 10.0 / 9.0;

void apply_brake_device_state(NLSection* section) {
    auto const* brake_device = section->brake.get();
    if (brake_device != nullptr) {
        section->brake_command = static_cast<BrakeCommand>(brake_device->active);
    }
}

void regulate_centering_speed(NLSection* section, NLTrain const* train, double lower_speed, double upper_speed) {
    auto const speed = train->speed;
    if (speed > upper_speed) {
        section->brake_command = BrakeCommand::closed;
        return;
    }
    if (speed < lower_speed) {
        section->brake_command = BrakeCommand::open;
    }
}

}

double StationStateMachine::train_center_offset() const {
    return section->length * -0.5 + train_on_section->center_distance - center_offset;
}

void StationStateMachine::center_train_with_transport(double offset) {
    auto const distance = std::fabs(offset);
    auto speed_limit = std::fabs(section->settings.transport_speed);
    if (gentle_centering) {
        if (distance < 0.5) {
            speed_limit = std::min(speed_limit, 5.0 / 36.0);
        } else if (distance < 2.0) {
            speed_limit = std::min(speed_limit, CENTERING_SPEED_MEDIUM);
        } else if (distance < 5.0) {
            speed_limit = std::min(speed_limit, CENTERING_SPEED_FAST);
        }
    } else if (distance < 1.0) {
        speed_limit = std::min(speed_limit, CENTERING_SPEED_MEDIUM);
    } else if (distance < 2.5) {
        speed_limit = std::min(speed_limit, CENTERING_SPEED_FAST);
    }
    speed_limit = distance < speed_limit ? distance : speed_limit;
    auto const target_speed = offset > 0.0 ? -speed_limit : speed_limit;
    if (distance < centering_tolerance) {
        section->brake_command = BrakeCommand::closed;
        if (train->standstill_time > 0.5) {
            start_loading_times();
        }
        return;
    }
    if (train->speed > std::fabs(speed_limit) + 2.0) {
        section->brake_command = BrakeCommand::closed;
        return;
    }
    section->brake_command = BrakeCommand::open;
    section->transport_command = TransportCommand::run;
    section->transport_speed = target_speed;
    section->transport_acceleration = config::gravity * 0.7;
    section->transport_deceleration = config::gravity * 0.6;
}

void StationStateMachine::center_train_without_transport(double offset) {
    auto const distance = std::fabs(offset);
    auto upper_speed = 0.0;
    auto lower_speed = 0.0;
    if (force_fallback_centering) {
        upper_speed = std::max(std::sqrt(distance) * 1.5, 1.0);
        lower_speed = upper_speed * 0.6;
    } else {
        auto const maximum_speed = gentle_centering ? 5.0 : 8.0;
        auto const minimum_speed = gentle_centering ? 0.4 : 0.6;
        auto limited_speed = distance < maximum_speed ? distance : maximum_speed;
        limited_speed = distance > minimum_speed ? limited_speed : minimum_speed;
        upper_speed = limited_speed;
        lower_speed = limited_speed * 0.5;
    }
    auto const tolerance = centering_tolerance;
    auto finish_or_fall_back = [&] {
        if (!force_fallback_centering) {
            start_fallback_centering(false);
            return;
        }
        regulate_centering_speed(section, train, 8.0, 10.0);
    };
    auto wait_for_standstill = [&] {
        if (train->standstill_time >= 0.5) {
            start_loading_times();
        }
    };
    if (train->velocity >= 0.0) {
        if (!(offset >= -tolerance)) {
            regulate_centering_speed(section, train, lower_speed, upper_speed);
            return;
        }
        section->brake_command = BrakeCommand::closed;
        if (!(offset > tolerance)) {
            wait_for_standstill();
            return;
        }
        finish_or_fall_back();
        return;
    }
    if (!(offset <= tolerance)) {
        regulate_centering_speed(section, train, lower_speed, upper_speed);
        return;
    }
    section->brake_command = BrakeCommand::closed;
    if (!(offset < -tolerance)) {
        wait_for_standstill();
        return;
    }
    finish_or_fall_back();
}

void StationStateMachine::leave_station_synchronizer() {
    if (!ready_at_synchronizer) {
        return;
    }
    section->coaster->park->clear_station_ready(section);
    ready_at_synchronizer = false;
}

void StationStateMachine::join_station_synchronizer() {
    if (ready_at_synchronizer) {
        return;
    }
    section->coaster->park->set_station_ready(section);
    ready_at_synchronizer = true;
}

void StationStateMachine::center_train() {
    auto const offset = train_center_offset();
    if (section->transport != nullptr) {
        center_train_with_transport(offset);
    } else {
        center_train_without_transport(offset);
    }
    if (state != StationState::train_centering || !(train->standstill_time >= 3.0)) {
        return;
    }
    auto const silent = force_fallback_centering ? section->coaster->block_mode == BlockMode::full_manual : false;
    start_fallback_centering(silent);
}

void StationStateMachine::center_train_fallback() {
    auto* section = this->section;
    auto const offset = train_center_offset();
    close_brakes(section);
    auto const tolerance = centering_tolerance;
    auto override_speed = 0.0;
    if (centering_forward) {
        if (offset <= tolerance * 0.5) {
            start_loading_times();
            return;
        }
        override_speed = std::max(-offset, -CENTERING_SPEED_FAST);
    } else {
        if (offset >= tolerance * -0.5) {
            start_loading_times();
            return;
        }
        override_speed = std::min(-offset, CENTERING_SPEED_FAST);
    }
    section->fixed_speed_active = true;
    section->fixed_speed = override_speed;
}

void StationStateMachine::start_centering(TrainOnSection const* entry, bool use_fallback) {
    leave_station_synchronizer();
    train_on_section = entry;
    train = entry->train;
    auto const offset = section->length * -0.5 + entry->center_distance - center_offset;
    if (use_fallback || force_fallback_centering) {
        centering_forward = offset > 0.0;
        state = StationState::train_centering_fallback;
        return;
    }
    if (offset >= centering_tolerance && section->transport == nullptr) {
        centering_forward = offset > 0.0;
        state = StationState::train_centering_fallback;
        return;
    }
    state = StationState::train_centering;
    apply_brake_device_state(section);
}

void StationStateMachine::start_fallback_centering(bool silent) {
    auto const* coaster = section->coaster;
    if (!silent && !coaster->emergency_stop) {
        coaster->add_warning("It was impossible to park the train in the middle of the station properly. The train will be centered using a fallback method now. " "Please tweak the station and brake settings.");
    }
    auto const offset = section->length * -0.5 + train_on_section->center_distance - center_offset;
    centering_forward = offset > 0.0;
    state = StationState::train_centering_fallback;
}

void StationStateMachine::enter_forward(TrainOnSection const* entry) {
    leave_station_synchronizer();
    train_on_section = entry;
    train = entry->train;
    state = StationState::train_entering_forward;
}

void StationStateMachine::enter_backward(TrainOnSection const* entry) {
    leave_station_synchronizer();
    train_on_section = entry;
    train = entry->train;
    state = StationState::train_entering_backward;
}

void StationStateMachine::clear_block_found() {
    if (state == StationState::manual_dispatch_waiting_for_clear) {
        state = StationState::manual_dispatch_waiting_for_dispatch;
        return;
    }
    if (state != StationState::waiting_for_clear_block) {
        return;
    }
    state_time = 0;
    join_station_synchronizer();
    if (!section->settings.synchronized_stations.empty()) {
        state = StationState::waiting_for_other_stations;
        return;
    }
    state = automatic_dispatch ? StationState::waiting_for_advance : StationState::manual_dispatch_waiting_for_advance;
}

void StationStateMachine::wait_for_advance() {
    join_station_synchronizer();
    state = automatic_dispatch ? StationState::waiting_for_advance : StationState::manual_dispatch_waiting_for_advance;
}

void StationStateMachine::release_train() {
    if (train != nullptr) {
        train->control(TrainControl::randomize_passengers, 0.0);
    }
    state = StationState::idle;
    state_steps = 0;
    train_on_section = nullptr;
    train = nullptr;
}

void StationStateMachine::reset_and_leave_synchronizer() {
    leave_station_synchronizer();
    state = StationState::idle;
    state_steps = 0;
    train_on_section = nullptr;
    train = nullptr;
}

void StationStateMachine::start_loading_times() {
    state_time = 0;
    state = StationState::train_entered;
    auto dispatch_time = attraction_mode() || Main::instance()->timedemo_statistics != nullptr
                             ? section->settings.dispatch_time_mean
                             : random_normal(section->settings.dispatch_time_mean, section->settings.dispatch_time_deviation);
    auto const minimum = section->settings.minimum_dispatch_time;
    auto const maximum = section->settings.maximum_dispatch_time;
    dispatch_time = dispatch_time < minimum ? minimum : dispatch_time;
    dispatch_time = maximum < dispatch_time ? maximum : dispatch_time;
    synchronization_wait_limit = static_cast<float>(std::max(maximum - dispatch_time, 0.0));
    auto overhead = entered_wait_time;
    auto const* gates = section->gates.get();
    if (gates != nullptr && !section->settings.gates_disabled) {
        overhead = static_cast<float>(gates->operating_time * 2.0 + static_cast<double>(harness_check_time) + static_cast<double>(overhead));
    }
    auto const overhead_seconds = static_cast<double>(overhead);
    auto const remaining = static_cast<float>(dispatch_time - overhead_seconds);
    boarding_time = !(dispatch_time <= overhead_seconds) ? remaining : 0.0f;
}

bool StationStateMachine::ready_for_dispatch(bool check_harness) const {
    auto const* checked_train = train;
    if (checked_train == nullptr) {
        return false;
    }
    if (check_harness && (checked_train->harness_position != 0.0f || checked_train->harness_motion == HarnessMotion::opening) &&
        !section->settings.gates_disabled) {
        return false;
    }
    auto const* gates = section->gates.get();
    if (gates != nullptr && (gates->position != 0.0 || gates->opening || gates->closing)) {
        return false;
    }
    if (has_flyer_cars && (checked_train->flyer_position != 1.0f || checked_train->flyer_motion == FlyerMotion::untilting)) {
        return false;
    }
    auto const* platform = section->platform.get();
    if (platform == nullptr || !platform->is_required()) {
        return true;
    }
    if (platform->position != 0.0) {
        return false;
    }
    return platform->motion != DeviceMotion::increasing;
}

void StationStateMachine::continue_after_platform_closed() {
    if (has_flyer_cars) {
        state = StationState::unlocking_seats;
        train->control(TrainControl::untilt_flyer, 0.0);
        auto* seat_locker = section->seat_locker.get();
        if (seat_locker != nullptr && seat_locker->is_required()) {
            seat_locker->start_increasing();
        }
        return;
    }
    if (train->harness_position != 1.0f || train->harness_motion == HarnessMotion::closing) {
        state = StationState::opening_harness;
        train->control(TrainControl::open_harness, 0.0);
        return;
    }
    if (section->settings.gates_disabled) {
        state_time = 0;
        state = StationState::unloading;
        return;
    }
    auto* gates = section->gates.get();
    if (gates == nullptr) {
        return;
    }
    state = StationState::opening_gates;
    gates->open();
}

void StationStateMachine::continue_after_harness_check() {
    if (has_flyer_cars) {
        state = StationState::locking_seats;
        train->control(TrainControl::tilt_flyer, 0.0);
        auto* seat_locker = section->seat_locker.get();
        if (seat_locker != nullptr && seat_locker->is_required()) {
            seat_locker->start_decreasing();
        }
        return;
    }
    continue_after_seats_locked();
}

void StationStateMachine::continue_after_seats_locked() {
    auto* platform = section->platform.get();
    if (platform != nullptr && platform->is_required()) {
        platform->start_decreasing();
        state = StationState::opening_platform;
        return;
    }
    state = automatic_dispatch ? StationState::waiting_for_clear_block : StationState::manual_dispatch_waiting_for_clear;
}

void StationStateMachine::detect_flyer_cars() {
    auto const flyer_type = section->coaster->style->train_shape.flyer_type;
    has_flyer_cars = flyer_type == FlyerType::vekoma_flyer || flyer_type == FlyerType::band_m_flyer;
}

void StationStateMachine::start_with_train(TrainOnSection const* entry) {
    leave_station_synchronizer();
    train_on_section = entry;
    train = entry->train;
    boarding_time = 0;
    if (!section->settings.gates_disabled) {
        state = StationState::closing_harness;
        return;
    }
    continue_after_harness_check();
}

void StationStateMachine::update(float time_step) {
    auto* station_section = section;
    auto wait_for_manual_dispatch = [&] {
        state = StationState::manual_dispatch_waiting_for_clear;
    };
    switch (state) {
    case StationState::idle:
        ++state_steps;
        if (!ready_at_synchronizer || state_steps < 6) {
            return;
        }
        station_section->coaster->park->clear_station_ready(station_section);
        ready_at_synchronizer = false;
        return;
    case StationState::train_entering_forward: {
        auto const speed = std::fabs(station_section->settings.transport_speed);
        station_section->brake_command = BrakeCommand::open;
        station_section->fixed_speed_active = false;
        station_section->coupled_lift = nullptr;
        station_section->transport_command = TransportCommand::run;
        station_section->lift_command = LiftCommand::none;
        station_section->transport_speed = speed;
        station_section->transport_acceleration = station_section->settings.transport_acceleration;
        station_section->transport_deceleration = station_section->settings.transport_deceleration;
        if (!(train_center_offset() < 0.0)) {
            return;
        }
        state = StationState::train_centering;
        apply_brake_device_state(station_section);
        return;
    }
    case StationState::train_entering_backward:
        open_brakes(station_section);
        state = StationState::train_centering;
        apply_brake_device_state(station_section);
        return;
    case StationState::train_centering:
        station_section->fixed_speed_active = false;
        station_section->transport_command = TransportCommand::off;
        if (station_section->coaster->emergency_stop) {
            close_brakes(station_section);
            return;
        }
        center_train();
        return;
    case StationState::train_centering_fallback:
        if (station_section->coaster->emergency_stop) {
            close_brakes(station_section);
            return;
        }
        center_train_fallback();
        return;
    case StationState::train_entered: {
        state_time = state_time + time_step;
        close_brakes(station_section);
        if (!automatic_dispatch) {
            wait_for_manual_dispatch();
            return;
        }
        if (!(state_time > entered_wait_time)) {
            return;
        }
        auto* platform = station_section->platform.get();
        if (platform != nullptr && platform->is_required()) {
            platform->start_increasing();
            state = StationState::closing_platform;
            return;
        }
        continue_after_platform_closed();
        return;
    }
    case StationState::opening_harness:
        close_brakes(station_section);
        if (!automatic_dispatch) {
            wait_for_manual_dispatch();
            return;
        }
        if (train->harness_position != 1.0f || train->harness_motion == HarnessMotion::closing) {
            return;
        }
        state_time = 0;
        state = StationState::unloading;
        return;
    case StationState::unloading: {
        state_time = state_time + time_step;
        close_brakes(station_section);
        if (!automatic_dispatch) {
            wait_for_manual_dispatch();
            return;
        }
        auto const unloading_time = boarding_time;
        if (station_section->settings.gates_disabled) {
            if (!(state_time >= unloading_time)) {
                return;
            }
            boarding_time = unloading_time - unloading_time;
            continue_after_harness_check();
            return;
        }
        auto const half_time = unloading_time * 0.5f;
        if (!(state_time >= half_time)) {
            return;
        }
        boarding_time = unloading_time - half_time;
        auto* gates = station_section->gates.get();
        if (gates == nullptr) {
            return;
        }
        state = StationState::opening_gates;
        gates->open();
        return;
    }
    case StationState::opening_gates: {
        close_brakes(station_section);
        if (!automatic_dispatch) {
            wait_for_manual_dispatch();
            return;
        }
        auto const* gates = station_section->gates.get();
        if (gates != nullptr && (gates->position != 1.0 || gates->closing || gates->opening)) {
            return;
        }
        state_time = 0;
        state = StationState::boarding;
        return;
    }
    case StationState::boarding: {
        state_time = state_time + time_step;
        close_brakes(station_section);
        if (!automatic_dispatch) {
            wait_for_manual_dispatch();
            return;
        }
        if (!(state_time >= boarding_time)) {
            return;
        }
        auto* gates = station_section->gates.get();
        if (gates == nullptr) {
            return;
        }
        state = StationState::closing_gates;
        gates->close();
        return;
    }
    case StationState::closing_gates: {
        close_brakes(station_section);
        if (!automatic_dispatch) {
            wait_for_manual_dispatch();
            return;
        }
        auto const* gates = station_section->gates.get();
        if (gates != nullptr && (gates->position != 0.0 || gates->opening || gates->closing)) {
            return;
        }
        state = StationState::closing_harness_in_progress;
        train->control(TrainControl::close_harness, 0.0);
        return;
    }
    case StationState::closing_harness:
        state = StationState::closing_harness_in_progress;
        train->control(TrainControl::close_harness, 0.0);
        return;
    case StationState::closing_harness_in_progress:
        close_brakes(station_section);
        if (!automatic_dispatch) {
            wait_for_manual_dispatch();
            return;
        }
        if (train->harness_position != 0.0f || train->harness_motion == HarnessMotion::opening) {
            return;
        }
        state_time = 0;
        state = StationState::checking_harness;
        return;
    case StationState::checking_harness:
        state_time = state_time + time_step;
        close_brakes(station_section);
        if (!automatic_dispatch) {
            wait_for_manual_dispatch();
            return;
        }
        if (!(state_time >= harness_check_time)) {
            return;
        }
        continue_after_harness_check();
        return;
    case StationState::locking_seats:
        close_brakes(station_section);
        if (!automatic_dispatch) {
            wait_for_manual_dispatch();
            return;
        }
        if (!has_flyer_cars || train->flyer_position != 1.0f || train->flyer_motion == FlyerMotion::untilting) {
            return;
        }
        continue_after_seats_locked();
        return;
    case StationState::unlocking_seats: {
        close_brakes(station_section);
        if (!automatic_dispatch) {
            wait_for_manual_dispatch();
            return;
        }
        if (!has_flyer_cars || train->flyer_position != 0.0f || train->flyer_motion == FlyerMotion::tilting) {
            return;
        }
        if (train->harness_position != 1.0f || train->harness_motion == HarnessMotion::closing) {
            state = StationState::opening_harness;
            train->control(TrainControl::open_harness, 0.0);
            return;
        }
        if (station_section->settings.gates_disabled) {
            state_time = 0;
            state = StationState::unloading;
            return;
        }
        auto* gates = station_section->gates.get();
        if (gates == nullptr) {
            return;
        }
        state = StationState::opening_gates;
        gates->open();
        return;
    }
    case StationState::opening_platform: {
        close_brakes(station_section);
        if (!automatic_dispatch) {
            wait_for_manual_dispatch();
            return;
        }
        auto const* platform = station_section->platform.get();
        if (platform->position != 0.0 || platform->motion == DeviceMotion::increasing) {
            return;
        }
        state = StationState::waiting_for_clear_block;
        return;
    }
    case StationState::closing_platform: {
        close_brakes(station_section);
        if (!automatic_dispatch) {
            wait_for_manual_dispatch();
            return;
        }
        auto const* platform = station_section->platform.get();
        if (platform->position != 1.0 || platform->motion == DeviceMotion::decreasing) {
            return;
        }
        continue_after_platform_closed();
        return;
    }
    case StationState::waiting_for_clear_block:
        close_brakes(station_section);
        if (automatic_dispatch) {
            return;
        }
        wait_for_manual_dispatch();
        return;
    case StationState::waiting_for_other_stations: {
        state_time = state_time + time_step;
        close_brakes(station_section);
        if (!automatic_dispatch) {
            auto next_state = StationState::manual_dispatch_waiting_for_clear;
            if (ready_at_synchronizer) {
                station_section->coaster->park->clear_station_ready(station_section);
                ready_at_synchronizer = false;
                next_state = state == StationState::waiting_for_advance ? StationState::manual_dispatch_waiting_for_dispatch
                                                                        : StationState::manual_dispatch_waiting_for_clear;
            }
            state = next_state;
            return;
        }
        if (!station_section->coaster->park->synchronized_stations_ready(station_section) &&
            !(state_time >= synchronization_wait_limit)) {
            return;
        }
        wait_for_advance();
        return;
    }
    case StationState::waiting_for_advance:
        close_brakes(station_section);
        if (automatic_dispatch) {
            return;
        }
        state = StationState::manual_dispatch_waiting_for_dispatch;
        return;
    case StationState::manual_dispatch_waiting_for_clear:
        close_brakes(station_section);
        if (!automatic_dispatch) {
            return;
        }
        start_loading_times();
        return;
    case StationState::manual_dispatch_waiting_for_dispatch:
        close_brakes(station_section);
        if (!automatic_dispatch) {
            ready_for_dispatch(true);
            return;
        }
        start_loading_times();
        return;
    case StationState::manual_dispatch_waiting_for_advance:
        close_brakes(station_section);
        if (!automatic_dispatch) {
            return;
        }
        leave_station_synchronizer();
        start_loading_times();
        return;
    default:
        return;
    }
}

bool StationStateMachine::is_waiting_for_clear_block() const {
    return state == StationState::waiting_for_clear_block || state == StationState::manual_dispatch_waiting_for_clear;
}

bool StationStateMachine::is_waiting_for_other_stations() const {
    return state == StationState::waiting_for_other_stations || state == StationState::manual_dispatch_waiting_for_dispatch;
}

void StationStateMachine::describe_state(std::string* text) const {
    static constexpr std::array<char const*, 24> DESCRIPTIONS = {
        "Idle",
        "Train Entering Fwd",
        "Train Entering Bwd",
        "Train Centering",
        "Train Centering Fallback",
        "Train Entered",
        "Opening Harness",
        "Unloading",
        "Opening Gates",
        "Boarding",
        "Closing Gates",
        "Closing Harness",
        "Closing Harness",
        "Checking Harness",
        "Locking Seats",
        "Unlocking Seats",
        "Opening Platform",
        "Closing Platform",
        "Waiting for Clear Block",
        "Waiting for Other Stations",
        "Waiting for Advance",
        "Manual Dispatch Waiting For Clear",
        "Manual Dispatch Waiting For Dispatch",
        "Manual Dispatch Waiting For Advance",
    };
    auto const index = static_cast<std::int64_t>(static_cast<std::int8_t>(state));
    if (static_cast<std::uint64_t>(index) > 0x17) {
        text->assign("Unknown Station State");
        return;
    }
    text->assign(DESCRIPTIONS[static_cast<std::size_t>(index)]);
}

bool StationStateMachine::is_waiting_for_advance() const {
    return state == StationState::waiting_for_advance || state == StationState::manual_dispatch_waiting_for_advance;
}

void StationStateMachine::return_to_waiting_for_clear_block() {
    if (state == StationState::waiting_for_other_stations || state == StationState::waiting_for_advance) {
        state = StationState::waiting_for_clear_block;
        return;
    }
    if (state == StationState::manual_dispatch_waiting_for_dispatch || state == StationState::manual_dispatch_waiting_for_advance) {
        state = StationState::manual_dispatch_waiting_for_clear;
    }
}

void StationStateMachine::reset() {
    state = StationState::idle;
    state_steps = 0;
    train_on_section = nullptr;
    train = nullptr;
}

StationStateMachine::StationStateMachine(NLSection* owner) : section(owner) {
    auto const& style = *owner->coaster->style;
    auto const precise_parking = style.station.precise_parking;
    automatic_dispatch = true;
    gentle_centering = precise_parking;
    centering_tolerance = !precise_parking ? 0.15 : 0.02;
    center_offset = style.train_shape.station_center_distance;
    entered_wait_time = 1.0f;
    harness_check_time = 1.0f;
}

bool StationStateMachine::platform_blocks(StationPlatformDevice* platform, double position, DeviceMotion blocking_motion) {
    if (platform == nullptr || !platform->is_required()) {
        return false;
    }
    if (platform->position != position) {
        return true;
    }
    return platform->motion == blocking_motion;
}

bool StationStateMachine::gates_in_motion_or_open(StationGatesDevice const* gates) {
    if (gates == nullptr) {
        return false;
    }
    if (gates->position != 0.0) {
        return true;
    }
    if (gates->opening) {
        return true;
    }
    return gates->closing;
}

bool StationStateMachine::awaiting_manual_request(std::uint32_t last_state_offset) const {
    if (automatic_dispatch) {
        return false;
    }
    if (static_cast<std::uint32_t>(state) - 0x15u > last_state_offset) {
        return false;
    }
    return train != nullptr;
}

bool StationStateMachine::can_dispatch_manually() const {
    if (automatic_dispatch) {
        return false;
    }
    auto const* owner = section->coaster;
    if (owner->emergency_stop) {
        return false;
    }
    if (owner->block_mode == BlockMode::full_manual) {
        return false;
    }
    if (state != StationState::manual_dispatch_waiting_for_dispatch) {
        return false;
    }
    auto const* dispatched_train = train;
    if (dispatched_train == nullptr) {
        return false;
    }
    if (dispatched_train->harness_position != 0.0f || dispatched_train->harness_motion == HarnessMotion::opening) {
        if (!section->settings.gates_disabled) {
            return false;
        }
    }
    if (gates_in_motion_or_open(section->gates.get())) {
        return false;
    }
    if (has_flyer_cars) {
        if (dispatched_train->flyer_position != 1.0f) {
            return false;
        }
        if (dispatched_train->flyer_motion == FlyerMotion::untilting) {
            return false;
        }
    }
    auto* platform = section->platform.get();
    if (platform == nullptr || !platform->is_required()) {
        return true;
    }
    if (platform->position != 0.0) {
        return false;
    }
    return platform->motion != DeviceMotion::increasing;
}

bool StationStateMachine::apply_request(StationRequest request) {
    switch (request) {
    case StationRequest::manual_dispatch:
        if (!automatic_dispatch) {
            return false;
        }
        automatic_dispatch = false;
        return true;
    case StationRequest::automatic_dispatch:
        if (automatic_dispatch) {
            return false;
        }
        automatic_dispatch = true;
        return true;
    case StationRequest::dispatch:
        if (!can_dispatch_manually()) {
            return false;
        }
        wait_for_advance();
        return true;
    case StationRequest::open_gates: {
        if (!awaiting_manual_request(2)) {
            return false;
        }
        auto* gates = section->gates.get();
        if (gates == nullptr) {
            return false;
        }
        auto* platform = section->platform.get();
        if (platform != nullptr && platform->is_required()) {
            if (platform->position != 1.0) {
                return false;
            }
            if (platform->motion == DeviceMotion::decreasing) {
                return false;
            }
        }
        if (gates->position == 1.0 && !gates->closing && !gates->opening) {
            return false;
        }
        if (gates->opening) {
            return false;
        }
        if (!awaiting_manual_request(2)) {
            return false;
        }
        gates = section->gates.get();
        if (gates == nullptr) {
            return false;
        }
        gates->open();
        return true;
    }
    case StationRequest::close_gates: {
        if (!awaiting_manual_request(2)) {
            return false;
        }
        auto* gates = section->gates.get();
        if (gates == nullptr) {
            return false;
        }
        if (gates->position == 0.0 && !gates->opening && !gates->closing) {
            return false;
        }
        if (gates->closing) {
            return false;
        }
        if (!awaiting_manual_request(2)) {
            return false;
        }
        gates = section->gates.get();
        if (gates == nullptr) {
            return false;
        }
        gates->close();
        return true;
    }
    case StationRequest::open_harness: {
        if (!awaiting_manual_request(2)) {
            return false;
        }
        auto* platform = section->platform.get();
        if (platform != nullptr && platform->is_required()) {
            if (platform->position != 1.0) {
                return false;
            }
            if (platform->motion == DeviceMotion::decreasing) {
                return false;
            }
        }
        auto* target = train;
        if (has_flyer_cars) {
            if (target->flyer_position != 0.0f) {
                return false;
            }
            if (target->flyer_motion == FlyerMotion::tilting) {
                return false;
            }
        }
        if (target->harness_position == 1.0f && target->harness_motion != HarnessMotion::closing) {
            return false;
        }
        if (!awaiting_manual_request(2)) {
            return false;
        }
        target->control(TrainControl::open_harness, 0.0);
        return true;
    }
    case StationRequest::close_harness: {
        if (!awaiting_manual_request(2)) {
            return false;
        }
        auto* target = train;
        if (target->harness_position == 0.0f && target->harness_motion != HarnessMotion::opening) {
            return false;
        }
        target->control(TrainControl::close_harness, 0.0);
        return true;
    }
    case StationRequest::engage_platform: {
        if (!awaiting_manual_request(1)) {
            return false;
        }
        auto* platform = section->platform.get();
        if (platform == nullptr || !platform->is_required()) {
            return false;
        }
        if (platform->motion == DeviceMotion::decreasing || platform->motion == DeviceMotion::increasing) {
            return false;
        }
        if (platform->position == 1.0) {
            return false;
        }
        if (!awaiting_manual_request(2)) {
            return false;
        }
        platform = section->platform.get();
        if (platform == nullptr || !platform->is_required()) {
            return false;
        }
        platform->start_increasing();
        return true;
    }
    case StationRequest::disengage_platform: {
        if (!awaiting_manual_request(2)) {
            return false;
        }
        auto* target = train;
        if (gates_in_motion_or_open(section->gates.get())) {
            return false;
        }
        if (target->harness_position != 0.0f) {
            return false;
        }
        if (target->harness_motion == HarnessMotion::opening) {
            return false;
        }
        auto* platform = section->platform.get();
        if (platform == nullptr || !platform->is_required()) {
            return false;
        }
        if (platform->motion == DeviceMotion::decreasing || platform->motion == DeviceMotion::increasing) {
            return false;
        }
        if (platform->position == 0.0) {
            return false;
        }
        if (!awaiting_manual_request(2)) {
            return false;
        }
        platform = section->platform.get();
        if (platform == nullptr || !platform->is_required()) {
            return false;
        }
        platform->start_decreasing();
        return true;
    }
    case StationRequest::unlock_flyer_car: {
        if (!awaiting_manual_request(2)) {
            return false;
        }
        if (platform_blocks(section->platform.get(), 0.0, DeviceMotion::increasing)) {
            return false;
        }
        if (!has_flyer_cars) {
            return false;
        }
        auto* target = train;
        if (target->flyer_position == 0.0f && target->flyer_motion != FlyerMotion::tilting) {
            return false;
        }
        if (!awaiting_manual_request(2)) {
            return false;
        }
        target->control(TrainControl::untilt_flyer, 0.0);
        auto* seat_locker = section->seat_locker.get();
        if (seat_locker == nullptr || !seat_locker->is_required()) {
            return false;
        }
        seat_locker->start_increasing();
        return true;
    }
    case StationRequest::lock_flyer_car: {
        if (!awaiting_manual_request(2)) {
            return false;
        }
        auto* target = train;
        if (gates_in_motion_or_open(section->gates.get())) {
            return false;
        }
        if (target->harness_position != 0.0f) {
            return false;
        }
        if (target->harness_motion == HarnessMotion::opening) {
            return false;
        }
        if (platform_blocks(section->platform.get(), 0.0, DeviceMotion::increasing)) {
            return false;
        }
        if (!has_flyer_cars) {
            return false;
        }
        if (target->flyer_position == 1.0f && target->flyer_motion != FlyerMotion::untilting) {
            return false;
        }
        if (!awaiting_manual_request(2)) {
            return false;
        }
        target->control(TrainControl::tilt_flyer, 0.0);
        auto* seat_locker = section->seat_locker.get();
        if (seat_locker == nullptr || !seat_locker->is_required()) {
            return false;
        }
        seat_locker->start_decreasing();
        return true;
    }
    }
    return false;
}

bool StationStateMachine::control_state(StationControlQuery query) const {
    if (query == StationControlQuery::automatic_dispatch_active) {
        return automatic_dispatch;
    }
    if (query == StationControlQuery::dispatch_enabled) {
        if (automatic_dispatch) {
            return false;
        }
        auto const* owner = section->coaster;
        if (owner->emergency_stop) {
            return false;
        }
        if (owner->block_mode == BlockMode::full_manual) {
            return false;
        }
        if (state != StationState::manual_dispatch_waiting_for_dispatch) {
            return false;
        }
        return ready_for_dispatch(true);
    }
    switch (query) {
    case StationControlQuery::gates_open_enabled: {
        if (!awaiting_manual_request(2)) {
            return false;
        }
        auto const* gates = section->gates.get();
        if (gates == nullptr) {
            return false;
        }
        auto* platform = section->platform.get();
        if (platform != nullptr && platform->is_required()) {
            if (platform->position != 1.0) {
                return false;
            }
            if (platform->motion == DeviceMotion::decreasing) {
                return false;
            }
        }
        if (gates->position == 1.0 && !gates->closing && !gates->opening) {
            return false;
        }
        return !gates->opening;
    }
    case StationControlQuery::gates_open_active: {
        if (!awaiting_manual_request(2)) {
            return false;
        }
        auto const* gates = section->gates.get();
        if (gates == nullptr) {
            return false;
        }
        if (gates->position != 1.0) {
            return false;
        }
        if (gates->closing) {
            return false;
        }
        return !gates->opening;
    }
    case StationControlQuery::gates_close_enabled: {
        if (!awaiting_manual_request(2)) {
            return false;
        }
        auto const* gates = section->gates.get();
        if (gates == nullptr) {
            return false;
        }
        if (gates->position == 0.0 && !gates->opening && !gates->closing) {
            return false;
        }
        return !gates->closing;
    }
    case StationControlQuery::gates_close_active: {
        if (!awaiting_manual_request(2)) {
            return false;
        }
        auto const* gates = section->gates.get();
        if (gates == nullptr) {
            return false;
        }
        if (gates->position != 0.0) {
            return false;
        }
        if (gates->opening) {
            return false;
        }
        return !gates->closing;
    }
    case StationControlQuery::harness_open_enabled: {
        if (!awaiting_manual_request(2)) {
            return false;
        }
        auto* platform = section->platform.get();
        if (platform != nullptr && platform->is_required()) {
            if (platform->position != 1.0) {
                return false;
            }
            if (platform->motion == DeviceMotion::decreasing) {
                return false;
            }
        }
        if (has_flyer_cars) {
            if (train->flyer_position != 0.0f) {
                return false;
            }
            if (train->flyer_motion == FlyerMotion::tilting) {
                return false;
            }
        }
        if (train->harness_position != 1.0f) {
            return true;
        }
        return train->harness_motion == HarnessMotion::closing;
    }
    case StationControlQuery::harness_open_active:
        if (!awaiting_manual_request(2)) {
            return false;
        }
        if (train->harness_position != 1.0f) {
            return false;
        }
        return train->harness_motion != HarnessMotion::closing;
    case StationControlQuery::harness_close_enabled:
        if (!awaiting_manual_request(2)) {
            return false;
        }
        if (train->harness_position != 0.0f) {
            return true;
        }
        return train->harness_motion == HarnessMotion::opening;
    case StationControlQuery::harness_close_active:
        if (!awaiting_manual_request(2)) {
            return false;
        }
        if (train->harness_position != 0.0f) {
            return false;
        }
        return train->harness_motion != HarnessMotion::opening;
    case StationControlQuery::platform_engage_enabled: {
        if (!awaiting_manual_request(1)) {
            return false;
        }
        auto* platform = section->platform.get();
        if (platform == nullptr || !platform->is_required()) {
            return false;
        }
        if (platform->motion == DeviceMotion::decreasing || platform->motion == DeviceMotion::increasing) {
            return false;
        }
        return platform->position != 1.0;
    }
    case StationControlQuery::platform_engage_active: {
        if (!awaiting_manual_request(2)) {
            return false;
        }
        auto* platform = section->platform.get();
        if (platform == nullptr || !platform->is_required()) {
            return false;
        }
        if (platform->position != 1.0) {
            return false;
        }
        return platform->motion != DeviceMotion::decreasing;
    }
    case StationControlQuery::platform_disengage_enabled: {
        if (!awaiting_manual_request(2)) {
            return false;
        }
        if (gates_in_motion_or_open(section->gates.get())) {
            return false;
        }
        if (train->harness_position != 0.0f) {
            return false;
        }
        if (train->harness_motion == HarnessMotion::opening) {
            return false;
        }
        auto* platform = section->platform.get();
        if (platform == nullptr || !platform->is_required()) {
            return false;
        }
        if (platform->motion == DeviceMotion::decreasing || platform->motion == DeviceMotion::increasing) {
            return false;
        }
        return platform->position != 0.0;
    }
    case StationControlQuery::platform_disengage_active: {
        if (!awaiting_manual_request(2)) {
            return false;
        }
        auto* platform = section->platform.get();
        if (platform == nullptr || !platform->is_required()) {
            return false;
        }
        if (platform->position != 0.0) {
            return false;
        }
        return platform->motion != DeviceMotion::increasing;
    }
    case StationControlQuery::flyer_car_unlock_enabled:
        if (!awaiting_manual_request(2)) {
            return false;
        }
        if (platform_blocks(section->platform.get(), 0.0, DeviceMotion::increasing)) {
            return false;
        }
        if (!has_flyer_cars) {
            return false;
        }
        if (train->flyer_position != 0.0f) {
            return true;
        }
        return train->flyer_motion == FlyerMotion::tilting;
    case StationControlQuery::flyer_car_unlock_active:
        if (!awaiting_manual_request(2)) {
            return false;
        }
        if (!has_flyer_cars) {
            return false;
        }
        if (train->flyer_position != 0.0f) {
            return false;
        }
        return train->flyer_motion != FlyerMotion::tilting;
    case StationControlQuery::flyer_car_lock_enabled:
        if (!awaiting_manual_request(2)) {
            return false;
        }
        if (gates_in_motion_or_open(section->gates.get())) {
            return false;
        }
        if (train->harness_position != 0.0f) {
            return false;
        }
        if (train->harness_motion == HarnessMotion::opening) {
            return false;
        }
        if (platform_blocks(section->platform.get(), 0.0, DeviceMotion::increasing)) {
            return false;
        }
        if (!has_flyer_cars) {
            return false;
        }
        if (train->flyer_position != 1.0f) {
            return true;
        }
        return train->flyer_motion == FlyerMotion::untilting;
    case StationControlQuery::flyer_car_lock_active:
        if (!awaiting_manual_request(2)) {
            return false;
        }
        if (!has_flyer_cars) {
            return false;
        }
        if (train->flyer_position != 1.0f) {
            return false;
        }
        return train->flyer_motion != FlyerMotion::untilting;
    default:
        return false;
    }
}
}
