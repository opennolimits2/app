#include "nolimits/commands/add_roll_point_command.hpp"

#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/command_creation.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/single_pick_index_pick_object.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trigger.hpp"

#include <cstdint>

namespace nolimits {
engine::IntrusivePointer<NLCommand> AddRollPointCommand::create(Park* park, std::int32_t coaster_index, std::int32_t custom_track_index,
                                                                double vertex_span_position, double angle, bool vertical, bool strict, bool select,
                                                                bool keeps_duplicate) {
    auto* created = new AddRollPointCommand(park);
    created->coaster_index = coaster_index;
    created->custom_track_index = custom_track_index;
    created->vertex_span_position = vertex_span_position;
    created->angle = angle;
    created->vertical = vertical;
    created->strict = strict;
    created->inserted_index = -1;
    created->select = select;
    created->first_execution = true;
    created->keeps_duplicate = keeps_duplicate;
    return named_command(created, "Add Roll Point");
}

bool AddRollPointCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const track = coaster->custom_track_at(custom_track_index);
    TrackPoint* const point = new RollPoint(vertex_span_position, angle, vertical, strict);
    engine::IntrusivePointer<TrackPoint> const owned_point(point);
    auto inserted = false;
    if (!first_execution || keeps_duplicate || !track->has_nearby_track_point(point)) {
        coaster->insert_point(track, point, inserted_index);
        if (select && first_execution) {
            point->set_pick_selected(1, 0);
        }
        inserted = true;
    }
    first_execution = false;
    return inserted;
}

void AddRollPointCommand::undo(engine::JobState*) {
    park->remove_inserted_point(coaster_index, custom_track_index, inserted_index);
}
}
