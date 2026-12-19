#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster_commands.hpp"
#include "nolimits/command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_tunnel.hpp"
#include "nolimits/transfer_table_settings.hpp"
#include "nolimits/transfer_table_special_track.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
struct SpecialTrackProperties;

struct SpecialTrackPropertiesCommand : ParkCommand {
    std::int32_t coaster_index = 0;
    std::int32_t special_track_index = 0;
    std::string name;
    std::int32_t state = 0;
    engine::Vector3<double> position;
    engine::Vector3<double> rotation;
    TransferTableSettings transfer_table_settings;
    SwitchTrackStyle switch_style;
    float switch_time = 1;
    bool locked = false;
    std::string previous_name;
    std::int32_t previous_state = 0;
    engine::Vector3<double> previous_position;
    engine::Vector3<double> previous_rotation;
    TransferTableSettings previous_transfer_table_settings;
    SwitchTrackStyle previous_switch_style;
    float previous_switch_time = 1;
    bool previous_locked = false;
    bool first_execution = true;

    SpecialTrackPropertiesCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_special_track_index);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    bool edit_transfer_table(TransferTableSpecialTrack& transfer_table);
    bool edit_switch_track(SwitchTrackSpecialTrack& switch_track);
    bool apply_transfer_table(engine::JobState* job_state, NLCoaster* coaster, TransferTableSpecialTrack& transfer_table);
    bool apply_switch_track(NLCoaster* coaster, SwitchTrackSpecialTrack& switch_track);

private:
    static bool finish_property_change(NLCoaster* coaster);
    static bool reject_missing_properties();
    bool edit_tilt_element(SpecialTrackProperties const& local);
    bool edit_transfer_table_dialog(SpecialTrackProperties const& local);
    template <typename Command>
    void add_delete_connection_command(engine::JobState* job_state, std::int32_t connection_index);
};
}
