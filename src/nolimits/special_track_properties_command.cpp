#include "nolimits/commands/special_track_properties_command.hpp"

#include "engine/intrusive_pointer.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/delete_plug_connection_command.hpp"
#include "nolimits/commands/delete_socket_connection_command.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/park.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/special_track_connection_access.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/transfer_table_special_track.hpp"
#include "nolimits/unit_system_calls.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace nolimits {

template <typename Command>
void SpecialTrackPropertiesCommand::add_delete_connection_command(engine::JobState* job_state, std::int32_t connection_index) {
    auto* const created = new Command(park, coaster_index, special_track_index, connection_index);
    engine::IntrusivePointer<NLCommand> const reference{created};
    add_preceding(job_state, created);
}

bool SpecialTrackPropertiesCommand::apply_transfer_table(engine::JobState* job_state, NLCoaster* coaster, TransferTableSpecialTrack& transfer_table) {
    auto& special_track = transfer_table;
    if (transfer_table.transfer_mode != SpecialTrackType::tilt_track) {
        auto const new_count = static_cast<std::int32_t>(transfer_table_settings.plug_count);
        auto const old_count = transfer_table.table_state_count;
        if (new_count < old_count) {
            std::int32_t index = old_count;
            do {
                index -= 1;
                if (checked_connection(special_track.previous_connections, index).track != nullptr) {
                    add_delete_connection_command<DeleteSocketConnectionCommand>(job_state, index);
                }
                if (checked_connection(special_track.next_connections, index).track != nullptr) {
                    add_delete_connection_command<DeletePlugConnectionCommand>(job_state, index);
                }
            } while (static_cast<std::int64_t>(index) > static_cast<std::int64_t>(static_cast<std::int32_t>(transfer_table_settings.plug_count)));
        }
    }
    special_track.set_name(name);
    special_track.set_placement(position, rotation);
    transfer_table.set_settings(transfer_table_settings);
    special_track.set_state(state, true);
    special_track.set_switch_time(switch_time);
    special_track.locked = locked;
    return finish_property_change(coaster);
}

}
