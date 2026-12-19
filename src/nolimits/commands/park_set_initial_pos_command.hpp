#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"

namespace nolimits {
struct ParkSetInitialPosCommand : ParkCommand {
    static engine::IntrusivePointer<NLCommand> create(Park* park, bool enabled, engine::Vector3<float> const& position, float yaw,
                                                    float pitch);

    using ParkCommand::ParkCommand;
    bool enabled = false;
    engine::Vector3<float> position;
    float yaw = 0;
    float pitch = 0;
    bool previous_enabled = false;
    engine::Vector3<float> previous_position;
    float previous_yaw = 0;
    float previous_pitch = 0;

    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
