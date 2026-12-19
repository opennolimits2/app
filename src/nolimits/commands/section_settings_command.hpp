#pragma once

#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_tunnel.hpp"

#include <cstdint>

namespace nolimits {
struct SectionSettingsCommand : ParkCommand {
    std::int32_t coaster_index = 0;
    std::int32_t track_index = 0;
    std::int32_t section_index = 0;
    SectionSettings settings;
    SectionSettings previous_settings;
    bool first_execution = true;

    SectionSettingsCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_track_index, std::int32_t new_section_index);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    bool edit_lift_settings(NLCoaster& coaster, NLSection& section);
    bool edit_transport_settings(NLCoaster& coaster, NLSection& section);
    bool edit_brake_settings(NLCoaster& coaster, NLSection& section, Track const& track);
    bool edit_storage_settings(NLCoaster& coaster, NLSection& section);
    bool edit_station_settings(NLCoaster& coaster, NLSection& section);
};
}
