#include "nolimits/commands/add_sec_type_separator_command.hpp"

#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/section_separator_point.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trigger.hpp"

namespace nolimits {
bool AddSecTypeSeparatorCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const track = coaster->custom_track_at(custom_track_index);
    TrackPoint* const point = new SectionSeparatorPoint(vertex_span_position, coaster->unnamed_section_name());
    engine::IntrusivePointer<TrackPoint> const owned_point(point);
    if (track->has_nearby_track_point(point)) {
        return false;
    }
    coaster->insert_point(track, point, inserted_index);
    return true;
}

void AddSecTypeSeparatorCommand::undo(engine::JobState*) {
    park->remove_inserted_point(coaster_index, custom_track_index, inserted_index);
}
}
