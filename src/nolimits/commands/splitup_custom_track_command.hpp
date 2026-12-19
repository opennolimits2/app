#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/splitup_commands.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct TrackPoint;

struct SplitupCustomTrackCommand : ParkCommand {
    std::int32_t coaster_index = 0;
    std::int32_t track_index = 0;
    std::int32_t vertex_index = 0;
    std::vector<TrackPointMemento> track_point_mementos;
    bool closed_circuit = false;
    bool split_in_middle = false;
    bool disconnected_previous_special_track = false;
    bool disconnected_next_special_track = false;
    std::int32_t previous_special_track_index = 0;
    std::int32_t previous_connection_index = 0;
    std::int32_t next_special_track_index = 0;
    std::int32_t next_connection_index = 0;

    SplitupCustomTrackCommand(Park* owner, std::int32_t coaster, std::int32_t track, std::int32_t vertex);
    ~SplitupCustomTrackCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;

private:
    void insert_front(TrackPoint* point);
};
}
