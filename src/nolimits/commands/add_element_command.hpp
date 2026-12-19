#pragma once

#include "engine/job_state.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/element.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct Park;

struct AddElementCommand : ParkCommand {
    static engine::IntrusivePointer<NLCommand> create(Park* park, std::int32_t coaster_index, std::int32_t target_track_index,
                                                    bool keeps_selection, ElementTrackData const* data, bool adds_trigger_point,
                                                    NLCommand* trailing_command, double trigger_position_fraction);

    engine::IntrusivePointer<NLCommand> trailing_command;
    ElementTrackData data;
    std::int32_t coaster_index = 0;
    std::int32_t target_track_index = -1;
    std::int32_t new_track_index = -1;
    double trigger_position_fraction = 0;
    bool keeps_selection = false;
    bool adds_trigger_point = false;

    AddElementCommand(Park* owner, std::int32_t coaster, std::int32_t target_track, bool keeps, ElementTrackData const* source,
                        bool adds_trigger, NLCommand* trailing, double trigger_fraction);
    ~AddElementCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    void append_to_track(engine::JobState* job_state, std::int32_t target_index, std::int32_t added_index);
};

}
