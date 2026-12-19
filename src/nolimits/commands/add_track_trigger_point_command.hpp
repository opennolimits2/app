#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_tunnel.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
struct AddTrackTriggerPointCommand : ParkCommand {
    static engine::IntrusivePointer<NLCommand> create(Park* park, std::int32_t coaster_index, std::int32_t custom_track_index,
                                                    double vertex_span_position, bool select, std::string const& trigger_name,
                                                    TriggerType trigger_type);

    using ParkCommand::ParkCommand;
    std::string trigger_name;
    double vertex_span_position = 0;
    std::int32_t coaster_index = 0;
    std::int32_t custom_track_index = 0;
    std::int32_t inserted_index = -1;
    TriggerType trigger_type{};
    bool select = false;
    bool first_execution = true;

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
