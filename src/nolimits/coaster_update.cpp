#include "engine/allege.hpp"
#include "engine/job_state.hpp"
#include "engine/system.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/message_log.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_point.hpp"

#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {

namespace {

constexpr double LASHED_DECELERATION = 6.0;
constexpr double SPEED_MODE_ACCELERATION_LIMIT = 1.0;
constexpr double CRASH_SPEED = 1.1;
constexpr float MINIMUM_TIME_STEP = 0x1p-22f;

struct TrainForces {
    double acceleration = 0;
    double deceleration = 0;
    bool limited = false;
};

NLSpecialTrack& special_track_at(std::vector<std::unique_ptr<NLSpecialTrack>> const& special_tracks, std::uint32_t index) {
    auto const size = special_tracks.size();
    ASSERT_VECTOR_INDEX(index, size);
    return *special_tracks[index];
}

TrainForces speed_mode_forces(NLTrain const& train, float time_step, double velocity) {
    auto const target = train.target_speed;
    auto base_deceleration = 0.0;
    auto acceleration = 0.0;
    if (target == 0) {
        base_deceleration = 1.0;
    } else if (time_step >= MINIMUM_TIME_STEP && velocity != target) {
        auto const wanted = (target - velocity) / static_cast<double>(time_step);
        auto const capped = std::fmin(wanted, SPEED_MODE_ACCELERATION_LIMIT) + 0.0;
        acceleration = wanted > -SPEED_MODE_ACCELERATION_LIMIT ? capped : -SPEED_MODE_ACCELERATION_LIMIT;
    }
    auto const deceleration = train.lashed_to_track ? base_deceleration + LASHED_DECELERATION : base_deceleration;
    return {.acceleration = acceleration + train.device_acceleration, .deceleration = deceleration, .limited = false};
}

TrainForces physical_forces(NLTrain const& train, FrictionModel const& friction_model, double velocity) {
    auto const base_deceleration = train.lashed_to_track ? LASHED_DECELERATION : 0.0;
    auto const gravity_part = train.lashed_to_track ? 0.0 : train.gravity_acceleration();
    auto const acceleration = gravity_part + train.device_acceleration;
    auto const friction = friction_model.deceleration(velocity);
    return {.acceleration = acceleration, .deceleration = base_deceleration + friction + train.device_deceleration, .limited = true};
}

double braked_velocity(double velocity, double step) {
    if (!(velocity > step)) {
        return velocity < -step && velocity < 0 ? velocity + step : 0.0;
    }
    return velocity - step;
}

}

bool NLTrain::stopped_by_impact() {
    if (!(speed > CRASH_SPEED)) {
        velocity = 0;
        speed = 0;
        return false;
    }
    return true;
}

void NLCoaster::update(float time_step) {
    ASSERT(!paused);
    if (!running) {
        return;
    }
    auto const start_time = engine::System::profiling_clock_nanoseconds();
    if (operating_mode == OperatingMode::maintenance_guarded && emergency_stop && block_mode == BlockMode::automatic && running && !paused) {
        auto all_standing = true;
        for (auto const& train : trains) {
            if (!train->on_track) {
                continue;
            }
            if (train->standstill_time < 1.0) {
                all_standing = false;
                break;
            }
        }
        if (all_standing) {
            set_block_mode(BlockMode::full_manual);
        }
    }
    auto const special_track_count = static_cast<std::int32_t>(special_tracks.size());
    for (std::int32_t index = 0; index < special_track_count; ++index) {
        auto& special_track = special_track_at(special_tracks, static_cast<std::uint32_t>(index));
        special_track.update(time_step);
    }
    if (block_reset_pending) {
        auto const first_train_length = trains.empty() ? 0.0 : trains[0]->length;
        if (block_system != nullptr) {
            for (auto const& node : block_system->nodes) {
                node->reset_ranges(first_train_length);
            }
            for (auto const& node : block_system->nodes) {
                node->clear_block_extension();
            }
        }
        for (auto* node : block_nodes) {
            node->propagate_block_extension();
        }
        block_reset_pending = false;
    }
    for (auto const& node : block_system->nodes) {
        node->update(time_step);
    }
    for (auto const& train : trains) {
        if (!train->on_track) {
            continue;
        }
        train->minimum_speed_active = false;
        train->maximum_speed_active = false;
        train->anti_rollback_clicking = false;
        train->minimum_speed_priority = 0;
        train->maximum_speed_priority = 0;
        train->device_acceleration = 0;
        train->device_deceleration = 0;
        train->minimum_speed = 0;
        train->maximum_speed = 0;
    }
    auto const track_count = static_cast<std::int32_t>(tracks.size());
    for (std::int32_t track_index = 0; track_index < track_count; ++track_index) {
        for (auto* section : track_at(static_cast<std::uint32_t>(track_index)).segmentation()->sections) {
            section->update(time_step);
            for (auto const& train : trains) {
                if (!train->on_track) {
                    continue;
                }
                TrackRange overlap;
                if (!section->range.first_intersection_in(train->span_ranges, overlap)) {
                    continue;
                }
                section->process_train(time_step, train.get(), overlap.length(TrackTrace::backbone));
            }
        }
    }
    auto crashed = false;
    auto const step = static_cast<double>(time_step);
    for (auto const& train : trains) {
        if (!train->on_track) {
            continue;
        }
        train->collided = false;
        auto const velocity_before = train->velocity;
        auto const forces = block_mode == BlockMode::full_manual && train->target_speed_active ? speed_mode_forces(*train, time_step, velocity_before)
                                                                                        : physical_forces(*train, *friction_model, velocity_before);
        auto const accelerated = forces.acceleration * step + velocity_before;
        auto velocity = braked_velocity(accelerated, forces.deceleration * step);
        if (forces.limited) {
            velocity = train->limited_velocity(velocity);
        }
        auto const previous_velocity = train->velocity;
        auto const average_velocity = (velocity + previous_velocity) * 0.5;
        auto const standstill_time = std::fabs(average_velocity) <= 0.0001 ? train->standstill_time + step : 0.0;
        auto const distance = average_velocity * step;
        auto const velocity_change = velocity - previous_velocity;
        train->standstill_time = standstill_time;
        train->velocity = velocity;
        train->speed = std::fabs(velocity);
        train->acceleration = velocity_change == 0 || !(time_step >= MINIMUM_TIME_STEP) ? 0.0 : velocity_change / step;
        train->step_distance = distance;
        if (distance == 0) {
            train->swept_ranges = train->occupied_ranges;
            continue;
        }
        if (move_train(*train, distance)) {
            continue;
        }
        if (!crashed && train->speed > CRASH_SPEED) {
            crashed = true;
        }
        train->collided = true;
        train->velocity = 0;
        train->speed = 0;
    }
    auto const train_count = static_cast<std::int32_t>(trains.size());
    for (std::int32_t first_index = 0; first_index < train_count - 1; ++first_index) {
        auto& first = *trains[first_index];
        if (!first.on_track) {
            continue;
        }
        for (std::int32_t second_index = first_index + 1; second_index < train_count; ++second_index) {
            auto& second = *trains[second_index];
            if (!second.on_track || !track_ranges_intersect(first.swept_ranges, second.swept_ranges)) {
                continue;
            }
            first.collided = true;
            second.collided = true;
            if (first.stopped_by_impact()) {
                crashed = true;
            }
            if (second.stopped_by_impact()) {
                crashed = true;
            }
        }
    }
    for (auto* node : block_nodes) {
        node->train_mask = 0;
        node->train_count = 0;
        std::int32_t train_index = 0;
        for (auto const& train : trains) {
            if (train->on_track && block_system->train_in_block(node, train->occupied_ranges)) {
                node->mark_train(train_index);
            }
            ++train_index;
        }
        if (node->train_count <= 1 || !node->reports_multiple_trains) {
            continue;
        }
        auto const& name = *node->block_name();
        if (name.empty()) {
            message_log_owner->messages.add_warning("Multiple trains on a block detected");
            continue;
        }
        std::string message = "Multiple trains on block '";
        message.append(name.data(), name.size());
        message.append("' detected");
        message_log_owner->messages.add_warning(message.c_str());
    }
    if (!crashed) {
        for (auto const& train : trains) {
            if (!train->on_track) {
                continue;
            }
            if (!train->collided) {
                if (train->step_distance != 0) {
                    train->position = train->next_position;
                    update_train_ranges(*train);
                }
                place_cars(*train, false);
            }
            update_car_frames(*train);
            train->update(time_step);
        }
    } else if (running) {
        engine::JobState job_state;
        message_log_owner->messages.add_error("C R A S H");
        handle_crash();
    }
    auto const trigger_track_count = static_cast<std::int32_t>(tracks.size());
    for (std::int32_t track_index = 0; track_index < trigger_track_count; ++track_index) {
        auto const& track = track_at(static_cast<std::uint32_t>(track_index));
        auto* const base_track = track.base_track;
        NLTrackPos position;
        for (auto const& track_point : base_track->track_points) {
            auto* const trigger_point = track_point->as_track_trigger_point();
            if (trigger_point == nullptr) {
                continue;
            }
            auto& trigger = *trigger_point->trigger;
            position.assign(track.step_coord_from_vertex_span_position(trigger_point->vertex_span_position), track);
            for (auto const& train : trains) {
                if (!train->on_track) {
                    continue;
                }
                process_trigger(trigger, *train, position, false);
            }
        }
        auto const* const temporary_triggers = base_track->temporary_triggers.get();
        if (temporary_triggers == nullptr) {
            continue;
        }
        for (auto const& temporary_trigger : *temporary_triggers) {
            position.assign(track.step_coord_from_vertex_span_position(temporary_trigger->position), track);
            for (auto const& train : trains) {
                if (!train->on_track) {
                    continue;
                }
                process_trigger(*temporary_trigger, *train, position, true);
            }
        }
    }
    for (auto const& train : trains) {
        if (!train->on_track) {
            continue;
        }
        train->update_animations();
    }
    auto const end_time = engine::System::profiling_clock_nanoseconds();
    update_duration = end_time - start_time + (update_duration >> 1);
}
}
