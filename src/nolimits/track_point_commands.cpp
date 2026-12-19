#include "nolimits/commands/add_track_trigger_point_command.hpp"

#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_commands.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/single_pick_index_pick_object.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_point.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint32_t POINT_CHANGES = 8;
}

void NLCoaster::insert_point(CustomTrack* track, TrackPoint* point, std::int32_t& inserted_index) {
    inserted_index = static_cast<std::int32_t>(track->track_points.size());
    track->add_track_point(point);
    std::uint32_t const point_changes = POINT_CHANGES;
    add_changes(point_changes);
}

void Park::remove_inserted_point(std::int32_t coaster_index, std::int32_t custom_track_index, std::int32_t inserted_index) {
    auto const coaster = retain_coaster(coaster_index);
    coaster->custom_track_at(custom_track_index)->remove_track_point(inserted_index);
    std::uint32_t const point_changes = POINT_CHANGES;
    coaster->add_changes(point_changes);
}

bool AddTrackTriggerPointCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const track = coaster->custom_track_at(custom_track_index);
    auto* const point = new TrackTriggerPoint(vertex_span_position, trigger_type);
    engine::IntrusivePointer<TrackPoint> const owned_point(point);
    auto inserted = false;
    if (!first_execution || !track->has_nearby_track_point(point)) {
        inserted_index = static_cast<std::int32_t>(track->track_points.size());
        point->trigger->name() = trigger_name;
        track->add_track_point(point);
        if (select && first_execution) {
            point->set_pick_selected(1, 0);
        }
        std::uint32_t const changes = POINT_CHANGES;
        coaster->add_changes(changes);
        inserted = true;
    }
    first_execution = false;
    return inserted;
}
}
