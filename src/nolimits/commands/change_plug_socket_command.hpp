#pragma once

#include "nolimits/commands/park_command.hpp"

#include <cstdint>

namespace nolimits {
struct CustomTrack;
struct NLSpecialTrack;

struct ChangePlugSocketCommand : ParkCommand {
    std::int32_t coaster_index = 0;
    std::int32_t special_track_index = 0;
    std::int32_t first_connection_index = 0;
    std::int32_t second_connection_index = 0;
    std::int32_t first_track_index = -1;
    std::int32_t second_track_index = -1;
    bool plug = false;

    ChangePlugSocketCommand(Park* owner, std::int32_t coaster, std::int32_t special_track, std::int32_t first_connection, std::int32_t second_connection,
                            bool plug_connection);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;

private:
    void connect(NLSpecialTrack* special_track, CustomTrack* first_track, CustomTrack* second_track) const;
};
}
