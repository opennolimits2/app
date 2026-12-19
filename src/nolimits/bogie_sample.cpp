#include "nolimits/bogie_sample.hpp"

#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/bogie_sample_totals.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/config.hpp"
#include "nolimits/section.hpp"
#include "nolimits/units.hpp"

#include <cmath>
#include <cstdint>
#include <utility>

namespace nolimits {
namespace {
constexpr auto EPSILON = 0x1p-22;
constexpr auto LIFT_START_SPEED = 0x1.aaaaaaaaaaaaap0;
constexpr auto LIFT_DECELERATION = units::acceleration(0.1);
constexpr auto LIFT_ACCELERATION = units::acceleration(0.5);
}

BogieSample::BogieSample() = default;

BogieSample::BogieSample(BogieSample&& source) : BogieSample() {
    last_position = source.last_position;
    section = source.section;
    phase = source.phase;
    ranges = source.ranges;
    coaster = std::move(source.coaster);
    friction_model = source.friction_model;
    offset = source.offset;
    train_point_offset = source.train_point_offset;
    train_offset = source.train_offset;
    occupancy_length = source.occupancy_length;
}

BogieSample::~BogieSample() = default;

void BogieSample::set_train_distances(double new_train_point_offset, double new_train_offset, double new_occupancy_length) {
    train_point_offset = new_train_point_offset;
    train_offset = new_train_offset;
    occupancy_length = new_occupancy_length;
}

void BogieSample::begin(NLTrackPos const& position, NLCoaster* new_coaster, engine::Vector2<double> const* new_offset) {
    offset = *new_offset;
    section = nullptr;
    phase = BogiePhase::outside;
    coaster = engine::IntrusivePointer<NLCoaster>::retained(new_coaster);
    friction_model = new_coaster->friction_model.get();
    engine::Matrix4x3rm<double> frame;
    position.track.frame_at(TrackTrace::heartline, position.step_coord, true, frame);
    last_position = frame.transform_point_xy(offset);
}

void BogieSample::advance(NLTrackPos const& position, BogieSampleTotals& totals, double speed) {
    double distance = 0;
    double section_length = 0;
    double target_speed = 0;
    double deceleration = 0;
    double transport_target_speed = 0;
    double acceleration = 0;
    double transport_deceleration = 0;
    double transport_acceleration = 0;
    double ratio = 0;
    double squared_ratio = 0;
    auto second_group_flag = false;
    auto peak_flag = false;
    auto first_group_flag = false;

    auto const* const segmentation = position.track.segmentation();
    auto const* const current_section = segmentation->section_at(position.step_coord);
    if (current_section != section) {
        section = current_section;
        phase = BogiePhase::entered;
    }
    engine::Matrix4x3rm<double> frame;
    position.track.frame_at(TrackTrace::heartline, position.step_coord, true, frame);
    auto const point = frame.transform_point_xy(offset);
    auto const delta_x = point.x - last_position.x;
    auto const delta_y = point.y - last_position.y;
    auto const delta_z = point.z - last_position.z;
    auto const squared_y = delta_y * delta_y;
    auto const step_length = std::sqrt(delta_z * delta_z + (delta_x * delta_x + squared_y));
    auto const height_loss = (last_position.y - point.y) * config::gravity;
    auto const friction = friction_model->deceleration(speed);
    auto const friction_work = friction * step_length;
    totals.height_energy = height_loss + totals.height_energy;
    totals.friction_energy = friction_work + totals.friction_energy;
    if (current_section == nullptr || current_section->settings.type == SectionType::track) {
        goto store_position;
    }
    section_length = current_section->SectionOrSegment::length(TrackTrace::center);
    distance = current_section->signed_distance_to(TrackTrace::center, position, ranges);
    switch (current_section->settings.type) {
    case SectionType::station:
        goto station_case;
    case SectionType::lift:
        goto lift_case;
    case SectionType::transport:
        goto transport_case;
    case SectionType::brake:
        goto brake_case;
    case SectionType::storage:
        goto storage_case;
    default:
        goto invalid_case;
    }

station_case:
    if (current_section->settings.pass_through_count == 0) {
        goto station_without_pass_through;
    }
station_transport:
    if (!current_section->settings.transport_enabled) {
        goto no_values;
    }
    deceleration = current_section->settings.transport_deceleration;
    second_group_flag = false;
    peak_flag = false;
    first_group_flag = false;
    if (!current_section->settings.brake_opened_by_transport) {
        target_speed = current_section->settings.transport_speed;
        acceleration = current_section->settings.transport_acceleration;
        goto set_transport_target_speed;
    }
    target_speed = current_section->settings.launch_speed;
    acceleration = current_section->settings.launch_acceleration;
    goto set_transport_target_speed;

lift_case:
    if (!current_section->settings.lift_stop_and_go) {
        goto lift_without_stop_and_go;
    }
    switch (phase) {
    case BogiePhase::triggered:
        goto lift_approach;
    case BogiePhase::stopping:
        goto lift_stopping;
    case BogiePhase::released:
        break;
    default:
        goto lift_default;
    }
    second_group_flag = false;
    target_speed = LIFT_START_SPEED;
    acceleration = LIFT_ACCELERATION;
    deceleration = LIFT_DECELERATION;
    transport_target_speed = 0;
    goto lift_peak;

transport_case:
    second_group_flag = false;
    peak_flag = false;
    first_group_flag = false;
    target_speed = current_section->settings.transport_speed;
    acceleration = current_section->settings.transport_acceleration;
    transport_target_speed = 0;
    transport_deceleration = 0;
    deceleration = current_section->settings.transport_deceleration;
    goto set_transport_acceleration;

brake_case:
    switch (phase) {
    case BogiePhase::triggered:
        goto brake_phase_two;
    case BogiePhase::released:
        break;
    default:
        goto brake_default;
    }
    second_group_flag = false;
    if (!current_section->settings.transport_enabled) {
        deceleration = current_section->settings.brake_deceleration;
        target_speed = current_section->settings.trim_speed;
        goto brake_zero_values;
    }
    deceleration = current_section->settings.transport_deceleration;
    if (!current_section->settings.brake_opened_by_transport) {
        target_speed = current_section->settings.transport_speed;
        acceleration = current_section->settings.transport_acceleration;
        goto brake_peak;
    }
    target_speed = current_section->settings.launch_speed;
    acceleration = current_section->settings.launch_acceleration;
    goto brake_peak;

storage_case:
    if (!current_section->settings.transport_enabled) {
        goto no_values;
    }
    second_group_flag = false;
    first_group_flag = false;
    target_speed = 25.0 / 18.0;
    acceleration = units::acceleration(0.2);
    deceleration = units::acceleration(0.2);
    peak_flag = true;
    goto set_transport_target_speed;

station_without_pass_through:
    switch (phase) {
    case BogiePhase::released:
        goto station_transport;
    case BogiePhase::triggered:
        goto station_phase_two;
    case BogiePhase::entered:
        break;
    default:
        goto invalid_case;
    }
    target_speed = train_offset;
    deceleration = distance - target_speed;
    target_speed = 0;
    transport_target_speed = section_length * target_speed;
    deceleration = deceleration - transport_target_speed;
    if (deceleration >= 0) {
        phase = BogiePhase::triggered;
        second_group_flag = false;
        first_group_flag = false;
        goto zero_values;
    }
    if (!current_section->settings.transport_enabled) {
        goto no_values;
    }
    second_group_flag = false;
    peak_flag = false;
    first_group_flag = false;
    target_speed = current_section->settings.transport_speed;
    acceleration = current_section->settings.transport_acceleration;
    transport_target_speed = 0;
    transport_deceleration = 0;
    deceleration = current_section->settings.transport_deceleration;
    goto set_transport_acceleration;

invalid_case:
    second_group_flag = false;
no_values:
    first_group_flag = false;
zero_values:
    transport_target_speed = 0;
    transport_deceleration = 0;
    transport_acceleration = 0;
    deceleration = 0;
    acceleration = 0;
    peak_flag = false;
    totals.ignores_height_energy = false;
    if (second_group_flag) {
        goto accumulate;
    }
    if (first_group_flag) {
        goto accumulate;
    }
    goto store_position;

lift_without_stop_and_go:
    target_speed = current_section->settings.lift_speed;
    acceleration = current_section->settings.lift_acceleration;
    transport_target_speed = 0;
    second_group_flag = false;
    first_group_flag = false;
    if (current_section->settings.lift_type == LiftType::friction_tire) {
        deceleration = current_section->settings.lift_deceleration;
        peak_flag = true;
        goto set_transport_deceleration;
    }
    if (current_section->settings.lift_type != LiftType::chain) {
        peak_flag = true;
        transport_deceleration = 0;
        transport_acceleration = 0;
        deceleration = 0;
        goto store_first_group_flag;
    }
    deceleration = units::acceleration(0.01);
    peak_flag = true;
    if (current_section->settings.anti_rollback) {
        transport_deceleration = units::acceleration(0.01);
        deceleration = deceleration + transport_deceleration;
    }
    goto set_transport_deceleration;

lift_approach:
    target_speed = 0x1.8e38e38e38e38p-1;
    acceleration = LIFT_ACCELERATION;
    deceleration = LIFT_DECELERATION;
    transport_target_speed = 2.0;
    transport_target_speed = section_length - transport_target_speed;
    transport_target_speed = transport_target_speed / section_length;
    transport_deceleration = std::fmin(transport_target_speed, 1.0);
    transport_deceleration = transport_target_speed > 0 ? transport_deceleration : 0.0;
    transport_target_speed = 0;
    transport_deceleration = static_cast<double>(static_cast<float>(transport_deceleration));
    transport_acceleration = train_point_offset;
    transport_acceleration = distance - transport_acceleration;
    transport_deceleration = section_length * transport_deceleration;
    transport_deceleration = transport_acceleration - transport_deceleration;
    second_group_flag = false;
    if (transport_deceleration >= 0) {
        phase = BogiePhase::stopping;
    }
    goto lift_peak;

lift_stopping:
    deceleration = std::fabs(speed);
    transport_target_speed = EPSILON;
    if (deceleration < transport_target_speed) {
        second_group_flag = false;
        first_group_flag = false;
        phase = BogiePhase::released;
        goto zero_values;
    }
    second_group_flag = false;
    deceleration = units::acceleration(0.05);
    peak_flag = true;
    target_speed = 0;
    transport_target_speed = 0;
    transport_deceleration = 0;
    transport_acceleration = 0;
    acceleration = 0;
    first_group_flag = true;
    goto store_first_group_flag;

lift_default:
    target_speed = LIFT_START_SPEED;
    acceleration = LIFT_ACCELERATION;
    deceleration = LIFT_DECELERATION;
    transport_target_speed = train_point_offset;
    transport_target_speed = distance - transport_target_speed;
    transport_deceleration = -0.5;
    transport_deceleration = section_length * transport_deceleration;
    transport_deceleration = transport_target_speed + transport_deceleration;
    transport_target_speed = 0;
    second_group_flag = false;
    if (transport_deceleration >= 0) {
        phase = BogiePhase::triggered;
    }
lift_peak:
    peak_flag = true;
    transport_deceleration = 0;
    transport_acceleration = 0;
    first_group_flag = true;
    goto store_first_group_flag;

brake_phase_two:
    if (!current_section->settings.complete_stop) {
        deceleration = current_section->settings.brake_deceleration;
        target_speed = current_section->settings.trim_speed;
        acceleration = 0;
        if (!current_section->settings.transport_enabled) {
            second_group_flag = false;
            goto brake_peak;
        }
        transport_acceleration = current_section->settings.transport_acceleration;
        transport_deceleration = current_section->settings.transport_deceleration;
        transport_target_speed = current_section->settings.transport_speed;
        if (current_section->settings.brake_opened_by_transport) {
            phase = BogiePhase::released;
        }
        second_group_flag = true;
        peak_flag = true;
        goto brake_state;
    }
    target_speed = std::fabs(speed);
    deceleration = EPSILON;
    if (!(target_speed < deceleration)) {
        deceleration = current_section->settings.brake_deceleration;
        target_speed = 0;
        if (!current_section->settings.transport_enabled) {
            second_group_flag = false;
            goto brake_zero_values;
        }
        transport_deceleration = current_section->settings.transport_deceleration;
        second_group_flag = true;
        transport_target_speed = 0;
        transport_acceleration = 0;
        acceleration = 0;
        peak_flag = true;
        goto brake_state;
    }
    second_group_flag = false;
    peak_flag = false;
    phase = BogiePhase::released;
    target_speed = 0;
    transport_target_speed = 0;
    transport_deceleration = 0;
    transport_acceleration = 0;
    deceleration = 0;
    acceleration = 0;
    goto brake_state;

brake_default:
    transport_target_speed = 0;
    if (!current_section->settings.transport_enabled) {
        peak_flag = false;
        target_speed = 0;
        deceleration = 0;
        acceleration = 0;
    } else {
        acceleration = current_section->settings.transport_acceleration;
        deceleration = current_section->settings.transport_deceleration;
        peak_flag = true;
        target_speed = current_section->settings.transport_speed;
    }
    transport_deceleration = current_section->settings.trigger_section_position;
    transport_acceleration = current_section->settings.trigger_train_position == 1 ?train_point_offset : train_offset;
    transport_acceleration = distance - transport_acceleration;
    transport_deceleration = section_length * transport_deceleration;
    transport_deceleration = transport_acceleration - transport_deceleration;
    second_group_flag = false;
    if (transport_deceleration >= 0) {
        phase = BogiePhase::triggered;
    }
    transport_deceleration = 0;
    transport_acceleration = 0;
    goto brake_state;

station_phase_two:
    deceleration = std::fabs(speed);
    transport_target_speed = EPSILON;
    if (deceleration < transport_target_speed) {
        second_group_flag = false;
        first_group_flag = false;
        phase = BogiePhase::released;
        goto zero_values;
    }
    target_speed = train_point_offset;
    target_speed = distance - target_speed;
    deceleration = -0.5;
    deceleration = section_length * deceleration;
    target_speed = target_speed + deceleration;
    acceleration = 0;
    target_speed = engine::propagating_minimum(target_speed, acceleration);
    target_speed = std::fabs(target_speed);
    deceleration = 8.0;
    target_speed = engine::propagating_minimum(target_speed, deceleration);
    deceleration = current_section->settings.brake_deceleration;
    peak_flag = false;
    first_group_flag = false;
    if (!current_section->settings.transport_enabled) {
        second_group_flag = false;
        goto set_transport_target_speed;
    }
    transport_target_speed = current_section->settings.transport_speed;
    transport_acceleration = current_section->settings.transport_acceleration;
    transport_target_speed = transport_target_speed < target_speed ? transport_target_speed : target_speed;
    transport_deceleration = current_section->settings.transport_deceleration;
    second_group_flag = true;
    goto store_first_group_flag;

brake_zero_values:
    peak_flag = true;
    transport_target_speed = 0;
    transport_deceleration = 0;
    transport_acceleration = 0;
    acceleration = 0;
    goto brake_state;

brake_peak:
    peak_flag = true;
    transport_target_speed = 0;
    transport_deceleration = 0;
    transport_acceleration = 0;
brake_state:
    first_group_flag = peak_flag;
    peak_flag = false;
    totals.ignores_height_energy = false;
    if (second_group_flag) {
        goto accumulate;
    }
    if (first_group_flag) {
        goto accumulate;
    }
    goto store_position;

set_transport_target_speed:
    transport_target_speed = 0;
set_transport_deceleration:
    transport_deceleration = 0;
set_transport_acceleration:
    transport_acceleration = 0;
store_first_group_flag:
    totals.ignores_height_energy = first_group_flag;
    first_group_flag = true;
accumulate:
    {
        auto const previous_distance = distance - train_offset;
        auto const remaining = previous_distance - occupancy_length;
        auto const covered = section_length < previous_distance ? section_length : previous_distance;
        auto const zero = 0.0;
        auto reduced = engine::propagating_maximum(remaining, zero);
        reduced = covered - reduced;
        reduced = engine::propagating_maximum(reduced, zero);
        ratio = zero;
        if (section_length >= occupancy_length) {
            if (occupancy_length >= EPSILON) {
                auto const quotient = reduced / occupancy_length;
                auto const limited = std::fmin(quotient, 1.0);
                ratio = quotient > 0 ? limited : 0.0;
            }
            squared_ratio = ratio * ratio;
        } else {
            auto const quotient = reduced / section_length;
            auto const limited = std::fmin(quotient, 1.0);
            auto const bounded = quotient > 0 ? limited : zero;
            ratio = !(section_length >= EPSILON) ? zero : bounded;
            squared_ratio = ratio * ratio;
        }
    }
    if (first_group_flag) {
        auto const weight = ratio + totals.first_group_weight;
        totals.first_group_curve.x = acceleration * squared_ratio + totals.first_group_curve.x;
        totals.first_group_curve.y = deceleration * squared_ratio + totals.first_group_curve.y;
        totals.first_group_sum = target_speed * ratio + totals.first_group_sum;
        totals.first_group_weight = weight;
    }
    if (second_group_flag) {
        auto const weight = ratio + totals.second_group_weight;
        totals.second_group_curve.x = transport_acceleration * squared_ratio + totals.second_group_curve.x;
        totals.second_group_curve.y = transport_deceleration * squared_ratio + totals.second_group_curve.y;
        totals.second_group_sum = transport_target_speed * ratio + totals.second_group_sum;
        totals.second_group_weight = weight;
    }
    totals.length_sum = step_length + totals.length_sum;
    totals.sample_count = totals.sample_count + 1;
    if (peak_flag) {
        totals.has_peak = true;
        totals.peak_value = totals.peak_value < target_speed ? target_speed : totals.peak_value;
    }

store_position:
    last_position = point;
}
}
