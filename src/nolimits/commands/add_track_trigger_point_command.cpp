#include "nolimits/commands/add_track_trigger_point_command.hpp"

#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/command_creation.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_trigger.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
engine::IntrusivePointer<NLCommand> AddTrackTriggerPointCommand::create(Park* park, std::int32_t coaster_index, std::int32_t custom_track_index,
                                                                        double vertex_span_position, bool select, std::string const& trigger_name,
                                                                        TriggerType trigger_type) {
    auto* created = new AddTrackTriggerPointCommand(park);
    created->trigger_name = trigger_name;
    created->trigger_type = trigger_type;
    created->coaster_index = coaster_index;
    created->custom_track_index = custom_track_index;
    created->vertex_span_position = vertex_span_position;
    created->select = select;
    return named_command(created, "Add Track Trigger");
}

void AddTrackTriggerPointCommand::undo(engine::JobState*) {
    park->remove_inserted_point(coaster_index, custom_track_index, inserted_index);
}
}
