#include "nolimits/section.hpp"

#include "engine/allege.hpp"
#include "engine/job_state.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/anti_rollback_device.hpp"
#include "nolimits/arrow_friction_brake_device.hpp"
#include "nolimits/band_m_friction_brake_device.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/brake_device.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/bwd_off_fwd_switchable_device.hpp"
#include "nolimits/chain_device.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/device.hpp"
#include "nolimits/friction_brake_device.hpp"
#include "nolimits/lift_device.hpp"
#include "nolimits/magnetic_brake_device.hpp"
#include "nolimits/moveable_magnetic_brake_device.hpp"
#include "nolimits/nativemethods/native_methods.hpp"
#include "nolimits/option_names.hpp"
#include "nolimits/schwarzkopf_friction_brake_device.hpp"
#include "nolimits/station_gates_device.hpp"
#include "nolimits/station_platform_device.hpp"
#include "nolimits/station_seat_locker_device.hpp"
#include "nolimits/switchable_device.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/train.hpp"
#include "nolimits/transport_device.hpp"
#include "nolimits/transport_slot_build_info.hpp"
#include "nolimits/units.hpp"
#include "nolimits/woody_brake_device.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace nolimits {
namespace {
constexpr std::int32_t MAXIMUM_TRAIN_COUNT = 32;

constexpr double LIFT_START_SPEED = 0x1.aaaaaaaaaaaaap+0;
constexpr double LIFT_SLOW_SPEED = 0x1.8e38e38e38e38p-1;
constexpr double LIFT_ACCELERATION = units::acceleration(0.5);
constexpr double LIFT_DECELERATION = units::acceleration(0.1);
constexpr double CHAIN_LIFT_DECELERATION = units::acceleration(0.01);
constexpr float LIFT_PRIORITY = 2;

}

namespace {

void run_transport(NLSection const& section, TransportDevice* transport) {
    auto speed = section.transport_speed;
    if (!(speed > 0) && !(speed < 0)) {
        transport->set_direction(DeviceDirection::off);
        return;
    }
    transport->nominal_speed = std::fabs(speed);
    transport->nominal_acceleration = std::fabs(section.transport_acceleration);
    transport->nominal_deceleration = std::fabs(section.transport_deceleration);
    transport->set_direction(speed > 0 ? DeviceDirection::forward : DeviceDirection::backward);
}

void run_transport_with_train(NLSection const& section, TransportDevice* transport, bool behind_brake_position) {
    if (section.train_count == 0) {
        transport->stop();
        return;
    }
    auto velocity = section.trains[0].train->velocity;
    transport->nominal_speed = std::fabs(section.transport_speed);
    transport->nominal_acceleration = std::fabs(section.transport_acceleration);
    if (section.brake != nullptr && behind_brake_position) {
        if (section.settings.brake_opened_by_transport) {
            transport->set_direction(DeviceDirection::forward);
            return;
        }
        if (section.brake->active) {
            transport->set_direction(DeviceDirection::off);
            return;
        }
    }
    transport->set_direction(velocity < 0 ? DeviceDirection::backward : DeviceDirection::forward);
}

void run_lift_stop_and_go(NLSection& section, LiftDevice* lift, TrainOnSection const* overlapping, float time_step) {
    if (overlapping == nullptr) {
        section.lift_phase = LiftPhase::start;
        lift->set_direction(DeviceDirection::off);
        return;
    }
    switch (section.lift_phase) {
    case LiftPhase::start:
        lift->configure(LIFT_START_SPEED, LIFT_ACCELERATION, LIFT_DECELERATION);
        section.lift_phase = LiftPhase::approach;
        lift->set_direction(DeviceDirection::forward);
        return;
    case LiftPhase::approach:
        if (!(overlapping->center_distance >= section.lift_slowdown_position + -0.001)) {
            lift->set_direction(DeviceDirection::forward);
            return;
        }
        lift->configure(LIFT_SLOW_SPEED, LIFT_ACCELERATION, LIFT_DECELERATION);
        section.lift_phase = LiftPhase::stopping;
        lift->set_direction(DeviceDirection::forward);
        return;
    case LiftPhase::stopping:
        if (!(overlapping->rear_distance >= section.length - 2.0)) {
            lift->set_direction(DeviceDirection::forward);
            return;
        }
        lift->configure(LIFT_SLOW_SPEED, LIFT_ACCELERATION, units::acceleration(0.05));
        section.lift_phase = LiftPhase::waiting;
        section.lift_waiting_time = 0;
        lift->set_direction(DeviceDirection::off);
        return;
    case LiftPhase::waiting:
        section.lift_waiting_time = section.lift_waiting_time + time_step;
        if (!(section.lift_waiting_time > 3.0f)) {
            lift->set_direction(DeviceDirection::off);
            return;
        }
        lift->configure(LIFT_START_SPEED, LIFT_ACCELERATION, LIFT_DECELERATION);
        lift->set_direction(DeviceDirection::forward);
        section.lift_phase = LiftPhase::leaving;
        return;
    case LiftPhase::leaving:
        lift->set_direction(DeviceDirection::forward);
        return;
    }
}

}

void NLSection::control_brake(BrakeDevice* brake, NLCoaster const& owner, TrainOnSection const* overlapping, bool behind_brake_position,
                              bool has_transport) const {
    auto const& settings = this->settings;
    if (owner.emergency_stop && settings.brake_mode != BrakeMode::trim) {
        brake->close_brake();
        return;
    }
    if (owner.block_mode == BlockMode::full_manual) {
        return;
    }
    if (owner.operating_mode == OperatingMode::standard && settings.brake_mode == BrakeMode::trim) {
        if (has_transport && settings.brake_opened_by_transport) {
            brake->open_brake();
            return;
        }
        brake->trim_brake_behind_position(settings, overlapping, behind_brake_position);
        return;
    }
    switch (brake_command) {
    case BrakeCommand::open:
        brake->open_brake();
        return;
    case BrakeCommand::closed:
        brake->close_brake();
        return;
    case BrakeCommand::trim_behind_position:
        brake->trim_brake_behind_position(settings, overlapping, behind_brake_position);
        return;
    case BrakeCommand::trim:
        if (overlapping == nullptr) {
            brake->open_brake();
            return;
        }
        brake->trim_brake(settings, overlapping->train->speed);
        return;
    }
}

void NLSection::control_transport(TransportDevice* transport, NLCoaster const& owner, bool behind_brake_position) const {
    if (owner.emergency_stop) {
        transport->stop();
        return;
    }
    if (owner.block_mode == BlockMode::full_manual) {
        return;
    }
    switch (transport_command) {
    case TransportCommand::run:
        run_transport(*this, transport);
        return;
    case TransportCommand::run_with_train:
        run_transport_with_train(*this, transport, behind_brake_position);
        return;
    case TransportCommand::run_while_brake_open:
        if (brake != nullptr && brake->active) {
            transport->stop();
            return;
        }
        run_transport(*this, transport);
        return;
    case TransportCommand::off:
        break;
    }
    transport->set_direction(DeviceDirection::off);
}

void NLSection::control_lift(LiftDevice* lift, NLCoaster const& owner, TrainOnSection const* overlapping, float time_step) {
    if (owner.emergency_stop) {
        if (lift->direction != DeviceDirection::off) {
            lift->set_direction(DeviceDirection::off);
        }
        return;
    }
    if (owner.block_mode == BlockMode::full_manual) {
        lift->set_creep(false);
        return;
    }
    switch (lift_command) {
    case LiftCommand::forward:
        lift->set_creep(false);
        lift->set_direction(DeviceDirection::forward);
        return;
    case LiftCommand::creep_forward:
        lift->creep_forward();
        return;
    case LiftCommand::backward:
        lift->set_creep(false);
        lift->set_direction(DeviceDirection::backward);
        return;
    case LiftCommand::stop_and_go:
        lift->set_creep(false);
        run_lift_stop_and_go(*this, lift, overlapping, time_step);
        return;
    case LiftCommand::run_with_train:
        if (overlapping == nullptr) {
            lift->creep_forward();
            return;
        }
        lift->set_creep(false);
        lift->set_direction(DeviceDirection::forward);
        return;
    case LiftCommand::none:
    case LiftCommand::coupled:
        break;
    }
    lift->set_creep(false);
    lift->set_direction(DeviceDirection::off);
}

void NLSection::drive_train_by_lift(NLTrain* train, LiftDevice const* drive, bool coupled, double share) const {
    auto drive_speed = drive->speed();
    if (settings.lift_stop_and_go) {
        if (lift_phase >= LiftPhase::stopping) {
            if (lift_phase == LiftPhase::leaving) {
                return;
            }
            train->limit_maximum_speed(drive_speed, LIFT_PRIORITY);
            train->limit_minimum_speed(drive_speed, LIFT_PRIORITY);
            return;
        }
        if (train->velocity > drive_speed) {
            train->device_deceleration = drive->nominal_deceleration + train->device_deceleration;
        }
        train->limit_minimum_speed(drive_speed, LIFT_PRIORITY);
        train->limit_maximum_speed(drive->nominal_speed, LIFT_PRIORITY);
        return;
    }
    if (drive->disengaged) {
        return;
    }
    auto chain_lift = settings.lift_type == LiftType::chain;
    if (drive->train_reversed) {
        if (!coupled && train->velocity < drive_speed) {
            train->add_device_deceleration(share, chain_lift ? CHAIN_LIFT_DECELERATION : drive->nominal_deceleration);
        }
        train->limit_maximum_speed(drive_speed, LIFT_PRIORITY);
        return;
    }
    if (!coupled && train->velocity > drive_speed) {
        if (!chain_lift) {
            train->add_device_deceleration(share, drive->nominal_deceleration);
        } else {
            train->add_device_deceleration(share, CHAIN_LIFT_DECELERATION);
            if (settings.anti_rollback) {
                train->add_device_deceleration(share, CHAIN_LIFT_DECELERATION);
            }
        }
    }
    train->limit_minimum_speed(drive_speed, LIFT_PRIORITY);
}

void NLSection::drive_train_by_transport(NLTrain* train, double share) const {
    auto const* transport_device = transport.get();
    if (transport_device == nullptr) {
        return;
    }
    if (transport_device->direction == DeviceDirection::off) {
        train->add_device_deceleration(share, transport_device->nominal_deceleration);
        transport_device->update_train_sound(train->speed);
        return;
    }
    auto target = transport_device->nominal_acceleration == 0 ? transport_device->nominal_speed : transport_device->directed_speed();
    auto velocity = train->velocity;
    if (target < 0) {
        if (velocity > target) {
            auto amount = share * transport_device->nominal_acceleration;
            train->device_acceleration = train->device_acceleration - amount;
        } else if (velocity < target) {
            train->add_device_deceleration(share, transport_device->nominal_deceleration);
        }
    } else if (velocity < target) {
        auto amount = share * transport_device->nominal_acceleration;
        train->device_acceleration = train->device_acceleration + amount;
    } else if (velocity > target) {
        train->add_device_deceleration(share, transport_device->nominal_deceleration);
    }
    transport_device->update_train_sound(train->speed);
}

TrainOnSection const* NLSection::train_entry(NLTrain const* train) const {
    for (auto index = static_cast<std::int32_t>(train_count) - 1; index >= 0; --index) {
        if (trains[index].train == train) {
            return &trains[index];
        }
    }
    return nullptr;
}

bool NLSection::contains_train(NLTrain const* train) const {
    for (auto index = static_cast<std::int32_t>(train_count) - 1; index >= 0; --index) {
        if (trains[index].train == train) {
            return true;
        }
    }
    return false;
}

double NLSection::signed_distance_to(TrackTrace trace_index, NLTrackPos const& position, TrackRanges& ranges) const {
    auto const& range = this->range;
    ASSERT(!range.track.empty());
    NLTrackPos start = {.step_coord = range.range_start, .track = range.track};
    auto const* coaster = this->coaster;
    if (!coaster->track_ranges_between(start, position, true, ranges)) {
        ASSERT(coaster->track_ranges_between(position, start, true, ranges));
        return -track_ranges_length(ranges, trace_index);
    }
    auto forward_distance = track_ranges_length(ranges, trace_index);
    if (!(forward_distance > range.length(trace_index))) {
        return forward_distance;
    }
    if (!coaster->track_ranges_between(position, start, true, ranges)) {
        return forward_distance;
    }
    auto backward_distance = track_ranges_length(ranges, trace_index);
    if (backward_distance < forward_distance) {
        return -backward_distance;
    }
    return forward_distance;
}

double NLSection::add_train(NLTrain* train, double overlap_length) {
    auto fraction = 0.0;
    if (length <= train->occupancy_length) {
        if (length >= 0x1p-22) {
            fraction = overlap_length / length;
        }
    } else {
        fraction = train->inverse_occupancy_length * overlap_length;
    }
    ASSERT(train_count < MAXIMUM_TRAIN_COUNT);
    auto& entry = trains[train_count];
    ++train_count;
    entry.train = train;
    entry.overlap_length = overlap_length;
    if (most_overlapping_train == nullptr || most_overlapping_train->overlap_length < overlap_length) {
        most_overlapping_train = &entry;
    }
    auto share = fraction > 0 ? std::fmin(fraction, 1.0) : 0.0;
    entry.center_distance = signed_distance_to(TrackTrace::backbone, train->position, distance_ranges);
    entry.front_distance = signed_distance_to(TrackTrace::backbone, train->leading_end, distance_ranges);
    entry.rear_distance = signed_distance_to(TrackTrace::backbone, train->trailing_end, distance_ranges);
    return share;
}

void NLSection::process_train(float, NLTrain* train, double overlap_length) {
    auto share = add_train(train, overlap_length);
    if (fixed_speed_active) {
        auto priority = static_cast<float>(share);
        train->limit_minimum_speed(fixed_speed, priority);
        train->limit_maximum_speed(fixed_speed, priority);
        return;
    }
    if (auto* brake_device = brake.get(); brake_device != nullptr) {
        if (brake_device->active) {
            train->add_device_deceleration(share, settings.brake_deceleration);
        }
        brake_device->update_friction_sound(train->speed);
    }
    auto const* drive = coupled_lift;
    auto coupled = drive != nullptr && lift_command == LiftCommand::coupled;
    if (!coupled) {
        drive = lift.get();
    }
    if (drive != nullptr) {
        drive_train_by_lift(train, drive, coupled, share);
    } else {
        drive_train_by_transport(train, share);
    }
    auto const* anti_rollback_device = anti_rollback.get();
    if (anti_rollback_device == nullptr) {
        return;
    }
    train->limit_minimum_speed(0, 3.0f);
    if (anti_rollback_device->silent) {
        return;
    }
    auto velocity = train->velocity;
    if (drive == nullptr) {
        if (velocity > 0.3) {
            train->anti_rollback_clicking = true;
        }
        return;
    }
    auto nominal_speed = drive->nominal_speed;
    if (velocity > nominal_speed * 0.5 && velocity < nominal_speed + nominal_speed) {
        train->anti_rollback_clicking = true;
    }
}

void NLSection::update(float time_step) {
    auto const* overlapping = most_overlapping_train;
    auto* brake_device = brake.get();
    auto* lift_device = lift.get();
    auto* transport_device = transport.get();
    auto behind_brake_position = false;
    if (brake_device != nullptr) {
        brake_device->update(time_step);
        if (overlapping != nullptr) {
            auto distance = brake_position_at_center ? overlapping->center_distance : overlapping->front_distance;
            behind_brake_position = distance >= brake_position;
        }
        if (auto const* owner = coaster; owner != nullptr) {
            control_brake(brake_device, *owner, overlapping, behind_brake_position, transport_device != nullptr);
        }
    }
    if (transport_device != nullptr) {
        transport_device->update(time_step);
        if (lift_device == nullptr) {
            if (auto const* owner = coaster; owner != nullptr) {
                control_transport(transport_device, *owner, behind_brake_position);
            }
        }
    }
    if (auto* chain_device = chain.get(); chain_device != nullptr) {
        chain_device->update(time_step);
    }
    if (lift_device != nullptr) {
        lift_device->update(time_step);
        if (auto const* owner = coaster; owner != nullptr) {
            control_lift(lift_device, *owner, overlapping, time_step);
        }
    }
    if (auto* platform_device = platform.get(); platform_device != nullptr) {
        platform_device->update(time_step);
    }
    if (auto* seat_locker_device = seat_locker.get(); seat_locker_device != nullptr) {
        seat_locker_device->update(time_step);
    }
    if (auto* gates_device = gates.get(); gates_device != nullptr) {
        gates_device->update(time_step);
    }
    most_overlapping_train = nullptr;
    train_count = 0;
}

void NLSection::update_scene_objects() const {
    if (brake != nullptr) {
        brake->update_scene_objects();
    }
    if (transport != nullptr) {
        transport->update_scene_objects();
    }
    if (chain != nullptr) {
        chain->update_scene_objects();
    }
    if (lift != nullptr) {
        lift->update_scene_objects();
    }
    if (platform != nullptr) {
        platform->update_scene_objects();
    }
    if (seat_locker != nullptr) {
        seat_locker->update_scene_objects();
    }
    if (gates != nullptr) {
        gates->update_scene_objects();
    }
}

void NLSection::release_device_sounds() {
    if (brake != nullptr) {
        brake->release_sounds();
    }
    if (transport != nullptr) {
        transport->release_sounds();
    }
    if (lift != nullptr) {
        lift->release_sounds();
    }
    if (chain != nullptr) {
        chain->release_sounds();
    }
    if (platform != nullptr) {
        platform->release_sounds();
    }
    if (seat_locker != nullptr) {
        seat_locker->release_sounds();
    }
    if (gates != nullptr) {
        gates->release_sounds();
    }
    devices_prepared = false;
}

SectionSettings const* NLSection::section_settings() const {
    return &settings;
}

void NLSection::apply_transport_settings() const {
    auto* transport_device = transport.get();
    if (transport_device == nullptr) {
        return;
    }
    transport_device->nominal_speed = std::fabs(settings.transport_speed);
    transport_device->nominal_acceleration = std::fabs(settings.transport_acceleration);
    transport_device->nominal_deceleration = std::fabs(settings.transport_deceleration);
}

bool NLSection::has_devices() const {
    if (!devices_enabled) {
        return false;
    }
    return settings.type >= SectionType::station && settings.type <= SectionType::storage;
}

bool NLSection::is_chain_lift() const {
    return settings.type == SectionType::lift && settings.lift_type == LiftType::chain;
}

bool NLSection::shows_anti_rollback(bool suppressed) const {
    if (suppressed || !settings.anti_rollback || settings.type != SectionType::lift) {
        return false;
    }
    return settings.lift_type == LiftType::chain || settings.lift_type == LiftType::without_drive;
}

bool NLSection::has_friction_brakes() const {
    if (settings.type != SectionType::brake && settings.type != SectionType::station) {
        return false;
    }
    return settings.brake_type == BrakeType::friction;
}

bool NLSection::has_magnetic_brakes() const {
    if (settings.type != SectionType::brake && settings.type != SectionType::station) {
        return false;
    }
    return settings.brake_type == BrakeType::magnetic;
}

bool NLSection::has_friction_tires() const {
    switch (settings.type) {
    case SectionType::station:
    case SectionType::brake:
    case SectionType::storage:
        return settings.transport_enabled && settings.transport_type == TransportType::friction_tire;
    case SectionType::transport:
        return settings.transport_type == TransportType::friction_tire;
    case SectionType::lift:
        return settings.lift_type == LiftType::friction_tire;
    case SectionType::track:
        break;
    }
    return false;
}

bool NLSection::has_linear_motors() const {
    switch (settings.type) {
    case SectionType::station:
    case SectionType::brake:
    case SectionType::storage:
        return settings.transport_enabled && settings.transport_type == TransportType::linear_motor;
    case SectionType::transport:
        return settings.transport_type == TransportType::linear_motor;
    case SectionType::track:
    case SectionType::lift:
        break;
    }
    return false;
}

bool NLSection::is_block_capable() const {
    switch (settings.type) {
    case SectionType::station:
    case SectionType::storage:
        return true;
    case SectionType::lift:
        return !settings.lift_stop_and_go && !settings.lift_runs_with_train;
    case SectionType::brake:
        return settings.brake_mode == BrakeMode::block;
    case SectionType::track:
    case SectionType::transport:
        break;
    }
    return false;
}

void NLSection::assign_owner(NLCoaster const* owner, Track const* track) {
    coaster = owner;
    range.track = *track;
    if (owner == nullptr || track->base_track == nullptr) {
        return;
    }
    create_devices(owner->style.get());
}

namespace {
std::unique_ptr<BrakeDevice> create_brake_device(BrakeShape kind, DeviceSlot slot) {
    switch (kind) {
    case BrakeShape::friction_brake:
        return std::make_unique<FrictionBrakeDevice>(slot);
    case BrakeShape::friction_brake_wooden:
        return std::make_unique<WoodyBrakeDevice>(slot);
    case BrakeShape::friction_brake_bandm:
        return std::make_unique<BandMFrictionBrakeDevice>(slot);
    case BrakeShape::friction_brake_arrow:
        return std::make_unique<ArrowFrictionBrakeDevice>(slot);
    case BrakeShape::friction_brake_schwarzkopf:
        return std::make_unique<SchwarzkopfFrictionBrakeDevice>(slot);
    case BrakeShape::static_eddy_brake:
    case BrakeShape::static_eddy_brake_pseudo:
        return std::make_unique<MagneticBrakeDevice>(slot);
    case BrakeShape::moveable_eddy_brake:
        return std::make_unique<MoveableMagneticBrakeDevice>(slot);
    default:
        return std::make_unique<BrakeDevice>(slot);
    }
}
}

void NLSection::create_devices(CoasterStyle* style) {
    engine::JobState job_state;
    release_devices();
    auto const* const coaster = this->coaster;
    OptionNames options;
    coaster->collect_options(&options);
    SlotRequest const request = {.section_settings = &settings, .options = &options};
    if (style == nullptr || coaster == nullptr) {
        return;
    }
    auto* const track_style = style->track_style.get();
    if (settings.type == SectionType::station) {
        platform = std::make_unique<StationPlatformDevice>();
        seat_locker = std::make_unique<StationSeatLockerDevice>();
        if (!settings.gates_disabled) {
            auto const station_option = settings.station_display;
            auto const gates_option = station_option != StationBuildingOption::with_special_platform && station_option != StationBuildingOption::hide_all;
            gates = std::make_unique<StationGatesDevice>(gates_option);
        }
    }
    if (settings.type == SectionType::brake || settings.type == SectionType::station) {
        auto brake_selector = DeviceSlot::none;
        if (settings.brake_type == BrakeType::magnetic) {
            brake_selector = DeviceSlot::second;
        } else if (settings.brake_type == BrakeType::friction) {
            brake_selector = DeviceSlot::first;
        }
        auto requested_kind = BrakeShape::none;
        if (brake_selector == DeviceSlot::first) {
            BrakeSlotBuildInfo info;
            info.reset();
            info.shape = BrakeShape::friction_brake;
            track_style->build_first_brake_slot(&job_state, &info, &request);
            requested_kind = info.shape;
        } else if (brake_selector == DeviceSlot::second) {
            BrakeSlotBuildInfo info;
            info.reset();
            info.shape = BrakeShape::static_eddy_brake;
            track_style->build_second_brake_slot(&job_state, &info, &request);
            requested_kind = info.shape;
        }
        auto const brake_blocked = style->is_brake_blocked(&settings);
        auto const brake_kind = brake_blocked != 0 ? BrakeShape::none : requested_kind;
        auto const brake_slot = brake_kind != BrakeShape::none ? brake_selector : DeviceSlot::none;
        brake = create_brake_device(brake_kind, brake_slot);
    }
    auto const builds_transport = settings.type == SectionType::transport ||
                                  ((settings.type == SectionType::station || settings.type == SectionType::brake ||
                                    settings.type == SectionType::storage) &&
                                   settings.transport_enabled);
    if (builds_transport) {
        auto transport_selector = DeviceSlot::none;
        if (settings.transport_type == TransportType::linear_motor) {
            transport_selector = DeviceSlot::second;
        } else if (settings.transport_type == TransportType::friction_tire) {
            transport_selector = DeviceSlot::first;
        }
        auto requested_kind = TransportShape::none;
        if (transport_selector == DeviceSlot::first) {
            TransportSlotBuildInfo info;
            info.reset();
            info.shape = TransportShape::friction_tire;
            track_style->build_first_transport_slot(&job_state, &info, &request);
            requested_kind = info.shape;
        } else if (transport_selector == DeviceSlot::second) {
            TransportSlotBuildInfo info;
            info.reset();
            info.shape = TransportShape::lsm;
            track_style->build_second_transport_slot(&job_state, &info, &request);
            requested_kind = info.shape;
        }
        auto const transport_slot = requested_kind != TransportShape::none ? transport_selector : DeviceSlot::none;
        if (settings.type == SectionType::storage) {
            settings.transport_deceleration = units::acceleration(0.2);
            settings.transport_speed = 25.0 / 18.0;
            settings.transport_acceleration = units::acceleration(0.2);
        }
        transport.reset(new TransportDevice(transport_slot, requested_kind));
    }
    if (settings.type != SectionType::lift) {
        return;
    }
    std::shared_ptr<BwdOffFwdSwitchableDevice> drive;
    auto const lift_type = settings.lift_type;
    auto drive_kind_is_two = false;
    auto drive_kind_is_extended = false;
    if (lift_type == LiftType::chain) {
        chain.reset(new ChainDevice);
        drive = chain;
    } else if (lift_type == LiftType::friction_tire) {
        ASSERT(transport == nullptr);
        auto requested_kind = TransportShape::none;
        {
            TransportSlotBuildInfo info;
            info.reset();
            info.shape = TransportShape::friction_tire;
            track_style->build_first_transport_slot(&job_state, &info, &request);
            requested_kind = info.shape;
        }
        auto const requested = requested_kind != TransportShape::none ? DeviceSlot::first : DeviceSlot::none;
        if (requested_kind >= TransportShape::lsm && requested_kind <= TransportShape::lim_large) {
            transport.reset(new TransportDevice(requested, requested_kind));
            drive_kind_is_extended = true;
        } else if (requested_kind == TransportShape::friction_tire) {
            transport.reset(new TransportDevice(requested, TransportShape::friction_tire));
            drive_kind_is_two = true;
        } else {
            transport.reset(new TransportDevice(requested, requested_kind));
        }
        drive = transport;
    }
    if (settings.anti_rollback && coaster->operating_mode != OperatingMode::maintenance_guarded) {
        auto const tire_drive = (drive_kind_is_two || drive_kind_is_extended) && track_style->chain.antiroll_skip_left_when_tire;
        auto const anti_rollback_active = tire_drive && track_style->chain.antiroll_skip_right_when_tire;
        anti_rollback = std::make_unique<AntiRollbackDevice>(settings.silent_lift ? 1 : 0, anti_rollback_active);
    }
    if (drive == nullptr) {
        return;
    }
    auto const lift_choice = settings.lift_motor_type;
    auto motor_sound_type = LiftMotorSoundType::none;
    if (lift_choice != LiftMotorType::silent_motor) {
        motor_sound_type = lift_type == LiftType::chain ? track_style->core.chain_lift_motor_sound_type
                                                         : track_style->core.tire_lift_motor_sound_type;
    }
    lift = std::make_unique<LiftDevice>(motor_sound_type, lift_choice == LiftMotorType::motor_at_end, std::move(drive));
}

void NLSection::release_devices() {
    transport.reset();
    brake.reset();
    lift.reset();
    chain.reset();
    anti_rollback.reset();
    platform.reset();
    seat_locker.reset();
    gates.reset();
}

void NLSection::release_device_scene_objects() {
    if (transport != nullptr) {
        transport->release_scene_objects();
    }
    if (brake != nullptr) {
        brake->release_scene_objects();
    }
    if (lift != nullptr) {
        lift->release_scene_objects();
    }
    if (chain != nullptr) {
        chain->release_scene_objects();
    }
    if (anti_rollback != nullptr) {
        anti_rollback->release_scene_objects();
    }
    if (platform != nullptr) {
        platform->release_scene_objects();
    }
    if (seat_locker != nullptr) {
        seat_locker->release_scene_objects();
    }
    if (gates != nullptr) {
        gates->release_scene_objects();
    }
}

NLSection::NLSection(std::string const& name) {
    type_changeable = true;
    devices_enabled = true;
    train_count = 0;
    most_overlapping_train = nullptr;
    length = 0;
    coupled_lift = nullptr;
    transport_speed = 0;
    transport_acceleration = 0;
    transport_deceleration = 0;
    fixed_speed = 0;
    brake_command = BrakeCommand::closed;
    transport_command = TransportCommand::off;
    lift_command = LiftCommand::none;
    lift_phase = LiftPhase::start;
    devices_prepared = false;
    fixed_speed_active = false;
    settings.name() = name;
}

NLSection::~NLSection() {
    release_devices();
}

void NLSection::apply_settings(SectionSettings const& settings) {
    this->settings = settings;
    auto const* const coaster = this->coaster;
    if (coaster == nullptr) {
        return;
    }
    create_devices(coaster->style.get());
}

namespace {
constexpr std::size_t ENTRY_POSITION_COUNT = 3;

constexpr std::int32_t MINIMUM_POSITION_COUNT = 3;

constexpr std::int32_t MAXIMUM_POSITION_COUNT = 0x7ffffffe;

constexpr double APEX_PROBE_STEP = 0.1;

constexpr double LOWEST_APEX_HEIGHT = -3.4028234663852886e38;

std::int32_t position_count_for(double length) {
    if (length >= 2147483647.0) {
        return MAXIMUM_POSITION_COUNT;
    }
    if (length <= -2147483648.0) {
        return MINIMUM_POSITION_COUNT;
    }
    auto const rounded = engine::saturating_truncation(length + (length >= 0 ? 0.5 : -0.5));
    auto const limited = std::min(rounded, MAXIMUM_POSITION_COUNT);
    if (rounded >= MINIMUM_POSITION_COUNT + 1) {
        return limited;
    }
    return MINIMUM_POSITION_COUNT;
}
}

double NLSection::find_trigger_distance() const {
    auto const& range = this->range;
    auto const probe_height = [&](double offset) {
        ASSERT(!range.track.empty());
        auto const start_distance = range.track.trace_distance(TrackTrace::backbone, range.range_start);
        auto const trace_length = range.track.trace_length(TrackTrace::backbone);
        auto const closed_circuit = range.track.is_closed_circuit();
        auto const distance = advance_track_position(closed_circuit, false, trace_length, start_distance, offset);
        ASSERT(!range.track.empty());
        engine::Matrix4x3rm<double> frame;
        range.track.frame_at_distance(TrackTrace::backbone, distance, true, frame);
        return frame.rows[1][3];
    };
    auto const section_length = range.length(TrackTrace::backbone);
    auto apex_distance = 0.0;
    auto threshold = LOWEST_APEX_HEIGHT;
    if (section_length >= 0) {
        auto apex_height = LOWEST_APEX_HEIGHT;
        auto probe_distance = 0.0;
        do {
            auto const height = probe_height(probe_distance);
            if (height > apex_height) {
                apex_distance = probe_distance;
                apex_height = height;
            }
            probe_distance += APEX_PROBE_STEP;
        } while (probe_distance <= section_length);
        threshold = apex_height + -3.0;
    }
    while (apex_distance > 0) {
        auto const previous_distance = apex_distance;
        auto const height = probe_height(previous_distance);
        apex_distance = previous_distance - APEX_PROBE_STEP;
        if (!(height > threshold)) {
            return previous_distance;
        }
    }
    return 0.0;
}

void NLSection::start(engine::JobState* job, NLTrain* train, double train_overlap_length) {
    DevicePositions entry_positions(ENTRY_POSITION_COUNT);
    sample_positions(entry_positions.size(), entry_positions.data());
    DevicePositions positions;
    positions.resize(static_cast<std::size_t>(position_count_for(range.length(TrackTrace::center))));
    sample_positions(positions.size(), positions.data());
    train_count = 0;
    most_overlapping_train = nullptr;
    length = range.length(TrackTrace::backbone);
    brake_command = BrakeCommand::closed;
    transport_command = TransportCommand::off;
    lift_command = LiftCommand::none;
    lift_phase = LiftPhase::start;
    coupled_lift = nullptr;
    auto station_center_distance = 0.0;
    if (auto const* const owner = coaster; owner != nullptr) {
        auto starts_unattended = false;
        switch (settings.type) {
        case SectionType::station:
            station_center_distance = owner->style->train_shape.station_center_distance;
            starts_unattended = true;
            break;
        case SectionType::storage:
            starts_unattended = true;
            break;
        case SectionType::lift:
            starts_unattended = !settings.lift_stop_and_go && !settings.lift_runs_with_train;
            break;
        case SectionType::brake:
            starts_unattended = settings.brake_mode == BrakeMode::block;
            break;
        default:
            break;
        }
        auto const operating_mode = owner->operating_mode;
        if (operating_mode == OperatingMode::scripted) {
            if (!starts_unattended) {
                if (transport != nullptr) {
                    transport_command = TransportCommand::run_with_train;
                    transport_speed = settings.transport_speed;
                    transport_acceleration = settings.transport_acceleration;
                    transport_deceleration = settings.transport_deceleration;
                }
                if (brake != nullptr) {
                    brake_command = BrakeCommand::trim;
                }
            }
        } else if (operating_mode == OperatingMode::standard) {
            if (!starts_unattended) {
                if (transport != nullptr) {
                    transport_command = TransportCommand::run_with_train;
                    transport_speed = settings.transport_speed;
                    transport_acceleration = settings.transport_acceleration;
                    transport_deceleration = settings.transport_deceleration;
                }
                if (lift != nullptr) {
                    if (settings.lift_stop_and_go) {
                        lift_command = LiftCommand::stop_and_go;
                        coupled_lift = nullptr;
                    } else if (settings.lift_runs_with_train) {
                        lift_command = LiftCommand::run_with_train;
                        coupled_lift = nullptr;
                    }
                }
            }
        }
    }
    fixed_speed_active = false;
    brake_position_at_center = false;
    fixed_speed = 0;
    brake_position = 0;
    trigger_distance = find_trigger_distance();
    lift_slowdown_position = range.length(TrackTrace::backbone) * 0.5 + station_center_distance;
    if (train != nullptr) {
        add_train(train, train_overlap_length);
    }
    if (brake != nullptr) {
        auto const brake_fraction = settings.trigger_section_position;
        auto const brake_fraction_limit = brake_fraction > 0 ? std::fmin(brake_fraction, 1.0) : 0.0;
        brake_position = range.length(TrackTrace::backbone) * brake_fraction_limit;
        brake_position_at_center = settings.trigger_train_position == 1;
        brake->start(job, entry_positions, true);
    }
    auto suppress_transport_sound_positions = false;
    if (lift != nullptr) {
        auto const& lift_position = !lift->motor_at_end ? entry_positions.front() : entry_positions.back();
        lift->start(job, lift_position, positions, settings.lift_speed, settings.lift_acceleration, settings.lift_deceleration);
        suppress_transport_sound_positions = lift->has_secondary_sound || settings.silent_lift;
    }
    if (transport != nullptr) {
        DevicePositions const no_positions;
        transport->start(job, suppress_transport_sound_positions ? no_positions : entry_positions, settings.transport_speed,
                         settings.transport_acceleration, settings.transport_deceleration);
    }
    if (chain != nullptr) {
        chain->start(job, positions, settings.lift_speed, settings.lift_acceleration, settings.lift_deceleration, settings.silent_lift);
    }
    if (platform != nullptr) {
        platform->start(job, entry_positions, train != nullptr);
    }
    if (seat_locker != nullptr) {
        seat_locker->start(job, entry_positions, train == nullptr);
    }
    if (gates != nullptr) {
        gates->start(job, entry_positions, true);
    }
    devices_prepared = true;
}
}
