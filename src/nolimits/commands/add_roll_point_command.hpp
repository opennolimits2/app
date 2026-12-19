#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_tunnel.hpp"

#include <cstdint>

namespace nolimits {
struct AddRollPointCommand : ParkCommand {
    static engine::IntrusivePointer<NLCommand> create(Park* park, std::int32_t coaster_index, std::int32_t custom_track_index,
                                                    double vertex_span_position, double angle, bool vertical, bool strict, bool select,
                                                    bool keeps_duplicate);

    using ParkCommand::ParkCommand;
    double vertex_span_position = 0;
    double angle = 0;
    std::int32_t coaster_index = 0;
    std::int32_t custom_track_index = 0;
    std::int32_t inserted_index = -1;
    bool vertical = false;
    bool strict = false;
    bool select = false;
    bool first_execution = true;
    bool keeps_duplicate = false;

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
