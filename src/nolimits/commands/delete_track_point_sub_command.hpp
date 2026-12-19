#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct Park;
struct TrackPoint;
struct SupportTrackPoint;

struct DeleteTrackPointSubCommand : ParkCommand {
    engine::IntrusivePointer<TrackPoint> track_point;
    SupportTrackPoint* support_point = nullptr;
    std::int32_t coaster_index = -1;
    std::int32_t track_index = -1;
    std::int32_t point_index = -1;

    DeleteTrackPointSubCommand(Park* owner_park, TrackPoint* deleted_track_point);
    ~DeleteTrackPointSubCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};
}
