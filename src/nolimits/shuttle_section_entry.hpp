#pragma once

#include "nolimits/block_system.hpp"
#include "nolimits/station.hpp"
#include "nolimits/track_trigger.hpp"

#include <cstdint>

namespace nolimits {
struct ShuttleSectionEntry {
    NLSection* section;
    NLTrain* train;
    std::int32_t transport_countdown;
    std::int32_t index;
    float state_time;
    ShuttleEntryState state;
    ShuttlePassDirection pass_direction;
    ShuttlePassDirection previous_pass_direction;
    bool follows_station;
    bool first_of_chain;
    bool marked;

    ShuttleSectionEntry(NLSection* new_section, std::int32_t new_index, bool new_follows_station, bool new_first_of_chain)
        : section(new_section),
          train(nullptr),
          transport_countdown(0),
          index(new_index),
          state_time(0),
          state(ShuttleEntryState::idle),
          pass_direction(ShuttlePassDirection::none),
          previous_pass_direction(ShuttlePassDirection::none),
          follows_station(new_follows_station),
          first_of_chain(new_first_of_chain),
          marked(false) {}

    void update_transport();
    void update_brake(float time_step);
    void update_lift();
    void update(float time_step);
};
}
