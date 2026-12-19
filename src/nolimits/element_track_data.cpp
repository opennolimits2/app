#include "nolimits/element.hpp"

#include "engine/matrix.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/element_draft.hpp"
#include "nolimits/element_vertex.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_tools.hpp"

namespace nolimits {
void ElementTrackData::apply_roll_points(CustomTrack& track) const {
    auto const total_length = track.total_arc_length();
    for (auto const& point : roll_points) {
        auto const fraction = point.fraction;
        auto const assign_end_roll = [&](RollPoint* end_point) {
            end_point->angle_in_degrees = point.reference_roll.angle * 57.29577951308232;
            end_point->vertical = point.reference_roll.vertical;
            end_point->strict = point.strict;
        };
        if (fraction == 0.0) {
            assign_end_roll(track.start_roll_point.get());
            continue;
        }
        if (fraction == 1.0) {
            assign_end_roll(track.end_roll_point.get());
            continue;
        }
        if (fraction < 0.0 || fraction > 1.0) {
            continue;
        }
        auto const position =
            track.vertex_span_position_from_step_coord(track.step_coord_from_arc_length(total_length * fraction));
        engine::IntrusivePointer<RollPoint> const roll_point{
            new RollPoint(position, point.reference_roll.angle * 57.29577951308232, point.reference_roll.vertical, point.strict)};
        track.add_track_point(roll_point.get());
    }
}

void ElementTrackData::assign_draft(ElementDraft const& draft) {
    roll_points.clear();
    vertices.clear();
    if (static_cast<void const*>(this) != static_cast<void const*>(&draft)) {
        vertices.assign(draft.vertices.begin(), draft.vertices.end());
    }
    roll_points.reserve(draft.roll_frames.size());
    for (auto const& roll : draft.roll_frames) {
        auto const reference = roll_angle(roll.frame, VerticalTolerance::degrees_15);
        ElementRollPoint point;
        point.fraction = roll.fraction;
        point.accumulated_roll = 0.0;
        point.reference_roll.angle = reference.angle;
        point.reference_roll.vertical = reference.vertical;
        point.strict = roll.strict;
        roll_points.push_back(point);
    }
}
}
