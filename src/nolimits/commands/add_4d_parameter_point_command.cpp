#include "nolimits/commands/add_4d_parameter_point_command.hpp"

#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/nl4d_parameter_point.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/single_pick_index_pick_object.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trigger.hpp"

namespace nolimits {
bool Add4DParameterPointCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const track = coaster->custom_track_at(custom_track_index);
    TrackPoint* const point = new NL4DParameterPoint(vertex_span_position, parameter);
    engine::IntrusivePointer<TrackPoint> const owned_point(point);
    auto inserted = false;
    if (!first_execution || !track->has_nearby_track_point(point)) {
        coaster->insert_point(track, point, inserted_index);
        if (select && first_execution) {
            point->set_pick_selected(1, 0);
        }
        inserted = true;
    }
    first_execution = false;
    return inserted;
}

void Add4DParameterPointCommand::undo(engine::JobState*) {
    park->remove_inserted_point(coaster_index, custom_track_index, inserted_index);
}
}
