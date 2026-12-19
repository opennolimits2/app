#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_tunnel.hpp"

#include <cstdint>

namespace nolimits {
struct VertexPropertiesCommand : ParkCommand {
    static engine::IntrusivePointer<NLCommand> create(Park* park, std::int32_t coaster_index, std::int32_t custom_track_index,
                                                    std::int32_t vertex_index, engine::Vector3<double> const& position, double weight,
                                                    bool locked, bool strict);

    using ParkCommand::ParkCommand;
    std::int32_t coaster_index = 0;
    std::int32_t custom_track_index = 0;
    std::int32_t vertex_index = 0;
    engine::Vector3<double> position;
    engine::Vector3<double> previous_position;
    double weight = 0;
    double previous_weight = 0;
    bool locked = false;
    bool previous_locked = false;
    bool strict = false;
    bool previous_strict = false;

    bool execute(engine::JobState*) override;
    void undo(engine::JobState*) override;
};
}
