#include "nolimits/shuttle_station_block_node.hpp"

#include "nolimits/block_system.hpp"
#include "nolimits/device.hpp"
#include "nolimits/lift_device.hpp"
#include "nolimits/section.hpp"
#include "nolimits/section_control.hpp"
#include "nolimits/shuttle_section_entry.hpp"
#include "nolimits/station.hpp"
#include "nolimits/train.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
struct TransportValues {
    double speed;
    double acceleration;
};

TransportValues transport_values(NLSection const* section) {
    if (section->settings.brake_opened_by_transport) {
        return {section->settings.launch_speed, section->settings.launch_acceleration};
    }
    return {section->settings.transport_speed, section->settings.transport_acceleration};
}

void run_transport(NLSection* section, double speed, double acceleration, double deceleration) {
    section->transport_command = TransportCommand::run;
    section->transport_speed = speed;
    section->transport_acceleration = acceleration;
    section->transport_deceleration = deceleration;
}

ShuttlePassDirection direction_from_velocity(NLTrain const* train) {
    return train->velocity < 0 || std::isunordered(train->velocity, 0.0) ? ShuttlePassDirection::backward : ShuttlePassDirection::forward;
}

}

void ShuttleStationBlockNode::activate_entries(std::vector<ShuttleSectionEntry>& entries, NLTrain* train, bool reverse) {
    for (auto& entry : entries) {
        entry.pass_direction = ShuttlePassDirection::none;
        entry.previous_pass_direction = ShuttlePassDirection::none;
        auto* const entry_section = entry.section;
        if (entry_section->settings.type == SectionType::lift) {
            entry.train = train;
            if (entry.first_of_chain && entry.follows_station == !reverse) {
                entry.state = !reverse ? ShuttleEntryState::lift_released_forward : ShuttleEntryState::lift_released;
            } else {
                entry.state = ShuttleEntryState::idle;
            }
            continue;
        }
        if (entry_section->settings.type != SectionType::transport) {
            entry.train = train;
            continue;
        }
        entry.transport_countdown = static_cast<std::int32_t>(entry_section->settings.shuttle_speeding_up_passes);
        entry.train = train;
        entry.state = ShuttleEntryState::transport_counting;
        auto const follows_station = entry.follows_station;
        auto const values = transport_values(entry_section);
        auto const speed = follows_station ? values.speed : -values.speed;
        auto const acceleration = follows_station ?values.acceleration : -values.acceleration;
        entry_section->transport_command = TransportCommand::run;
        entry_section->transport_speed = speed;
        entry_section->transport_acceleration = acceleration;
        entry_section->transport_deceleration = entry_section->settings.transport_deceleration;
    }
}

void ShuttleSectionEntry::update(float time_step) {
    if (train != nullptr) {
        auto const* const section_train = section->train_entry(train);
        auto const direction = pass_direction;
        if (section_train == nullptr) {
            previous_pass_direction = direction;
            pass_direction = ShuttlePassDirection::none;
        } else if (direction == ShuttlePassDirection::none) {
            previous_pass_direction = ShuttlePassDirection::none;
            pass_direction = direction_from_velocity(train);
        }
    }
    switch (section->settings.type) {
    case SectionType::lift:
        update_lift();
        return;
    case SectionType::brake:
        update_brake(time_step);
        return;
    case SectionType::transport:
        update_transport();
        return;
    default:
        return;
    }
}

void ShuttleSectionEntry::update_transport() {
    auto* const section_pointer = section;
    switch (state) {
    case ShuttleEntryState::transport_counting: {
        if (previous_pass_direction != ShuttlePassDirection::none) {
            if (--transport_countdown <= 0) {
                state = ShuttleEntryState::transport_finished;
                return;
            }
            auto const values = transport_values(section_pointer);
            auto const speed = previous_pass_direction == ShuttlePassDirection::forward ? -values.speed : values.speed;
            run_transport(section_pointer, speed, values.acceleration, section_pointer->settings.transport_deceleration);
            return;
        }
        if (pass_direction != ShuttlePassDirection::backward && pass_direction != ShuttlePassDirection::forward) {
            return;
        }
        auto const values = transport_values(section_pointer);
        auto const speed = pass_direction == ShuttlePassDirection::backward ? -values.speed : values.speed;
        run_transport(section_pointer, speed, values.acceleration, section_pointer->settings.transport_deceleration);
        return;
    }
    case ShuttleEntryState::transport_finished: {
        auto const& settings = section_pointer->settings;
        if (!settings.shuttle_speeding_down) {
            section_pointer->transport_command = TransportCommand::off;
            return;
        }
        if (previous_pass_direction == ShuttlePassDirection::forward || pass_direction == ShuttlePassDirection::backward) {
            run_transport(section_pointer, -settings.shuttle_speeding_down_minimum_speed, settings.launch_acceleration, settings.transport_deceleration);
            return;
        }
        if (previous_pass_direction == ShuttlePassDirection::backward || pass_direction == ShuttlePassDirection::forward) {
            run_transport(section_pointer, settings.shuttle_speeding_down_minimum_speed, settings.launch_acceleration, settings.transport_deceleration);
        }
        return;
    }
    default:
        section_pointer->transport_command = TransportCommand::off;
        return;
    }
}

void ShuttleStationBlockNode::update(float time_step) {
    state_machine.update(time_step);
    auto const reset_machine_to = [&](BlockState next_state) {
        state = next_state;
        state_machine.reset();
    };
    switch (state) {
    case BlockState::approaching_forward: {
        auto const* const entry = section->train_entry(train);
        if (entry == nullptr) {
            open_brakes(section);
            break;
        }
        train = entry->train;
        state = BlockState::station;
        state_machine.enter_forward(entry);
        break;
    }
    case BlockState::approaching_backward: {
        auto const* const entry = section->train_entry(train);
        if (entry == nullptr) {
            open_brakes(section);
            break;
        }
        train = entry->train;
        state = BlockState::station;
        state_machine.enter_backward(entry);
        break;
    }
    case BlockState::leaving_forward: {
        auto const* const entry = section->train_entry(train);
        if (entry != nullptr) {
            auto const deceleration = section->settings.transport_deceleration;
            open_brakes(section);
            auto const values = transport_values(section);
            run_transport(section, values.speed, values.acceleration, deceleration);
            break;
        }
        if (remaining_pass_throughs < 1) {
            reset_machine_to(BlockState::approaching_backward);
            break;
        }
        auto* const departing_train = train;
        pass_direction = ShuttlePassDirection::none;
        previous_pass_direction = ShuttlePassDirection::none;
        state = BlockState::pass_through;
        state_machine.reset();
        open_brakes(section);
        if (section->settings.transport_enabled) {
            section->transport_command = TransportCommand::run;
            section->transport_speed = -departing_train->velocity;
            section->transport_acceleration = section->settings.transport_acceleration;
            section->transport_deceleration = section->settings.transport_deceleration;
        }
        break;
    }
    case BlockState::leaving_backward: {
        auto const* const entry = section->train_entry(train);
        if (entry != nullptr) {
            open_brakes(section);
            if (!section->settings.transport_enabled) {
                auto const& preceding = preceding_entries;
                if (preceding.empty()) {
                    break;
                }
                auto* const lift = preceding[0].section->lift.get();
                if (lift == nullptr) {
                    break;
                }
                section->coupled_lift = lift;
                section->lift_command = LiftCommand::coupled;
                break;
            }
            auto const deceleration = section->settings.transport_deceleration;
            auto const values = transport_values(section);
            run_transport(section, -values.speed, values.acceleration, deceleration);
            break;
        }
        if (remaining_pass_throughs < 1) {
            reset_machine_to(BlockState::approaching_forward);
            break;
        }
        auto* const departing_train = train;
        pass_direction = ShuttlePassDirection::none;
        previous_pass_direction = ShuttlePassDirection::none;
        state = BlockState::pass_through;
        state_machine.reset();
        open_brakes(section);
        if (section->settings.transport_enabled) {
            section->transport_command = TransportCommand::run;
            section->transport_speed = departing_train->velocity;
            section->transport_acceleration = section->settings.transport_acceleration;
            section->transport_deceleration = section->settings.transport_deceleration;
        }
        break;
    }
    case BlockState::station: {
        if (state_machine.is_waiting_for_clear_block()) {
            state_machine.clear_block_found();
            break;
        }
        if (!state_machine.is_waiting_for_advance()) {
            break;
        }
        auto const reverse = section->settings.shuttle_backwards_start;
        state = !reverse ?BlockState::leaving_forward : BlockState::leaving_backward;
        state_machine.release_train();
        remaining_pass_throughs = section->settings.pass_through_count;
        activate_entries(following_entries, train, reverse);
        activate_entries(preceding_entries, train, reverse);
        break;
    }
    case BlockState::pass_through: {
        if (train == nullptr) {
            break;
        }
        auto const* const entry = section->train_entry(train);
        auto const direction = pass_direction;
        if (entry == nullptr) {
            previous_pass_direction = direction;
            pass_direction = ShuttlePassDirection::none;
        } else {
            auto const changed = direction == ShuttlePassDirection::none || direction != previous_pass_direction;
            if (direction == ShuttlePassDirection::none) {
                previous_pass_direction = ShuttlePassDirection::none;
                pass_direction = direction_from_velocity(train);
            }
            if (changed) {
                open_brakes(section);
                if (section->settings.transport_enabled) {
                    section->transport_command = TransportCommand::run;
                    section->transport_speed = train->velocity;
                    section->transport_acceleration = section->settings.transport_acceleration;
                    section->transport_deceleration = section->settings.transport_deceleration;
                }
            }
        }
        auto const remaining_direction = previous_pass_direction;
        if (remaining_direction == ShuttlePassDirection::backward) {
            if (--remaining_pass_throughs <= 0) {
                reset_machine_to(BlockState::approaching_forward);
            }
            break;
        }
        if (remaining_direction == ShuttlePassDirection::forward) {
            if (--remaining_pass_throughs <= 0) {
                reset_machine_to(BlockState::approaching_backward);
            }
        }
        break;
    }
    default:
        break;
    }
    update_entries(following_entries, time_step);
    update_entries(preceding_entries, time_step);
}

}
