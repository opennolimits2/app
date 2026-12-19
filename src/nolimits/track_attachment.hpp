#pragma once

#include "nolimits/track_handle.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct JobState;
}

namespace nolimits {
struct CustomTrack;
struct Segment;
struct SupportTrackPoint;

struct TrackAttachmentRecord {
    CustomTrack const* track = nullptr;
    Segment const* segment = nullptr;
    double tie_intersection_length = 0;
    double brake_and_transport_intersection_length = 0;
    double catwalk_intersection_length = 0;
    double trace_distance = 0;
};

enum class TrackAttachmentType {
    none,
    brake_tie_gap,
    brake_catwalk_gap,
    transport_tie_gap,
    transport_catwalk_gap,
    rail_connector_tie_gap,
    rail_connector_catwalk_gap,
};

enum class TrackAttachmentSide {
    ties = 1,
    catwalks = 2,
};

struct TrackAttachmentSpan {
    double half_extent = 0;
    double trace_distance = 0;
    TrackAttachmentType type = TrackAttachmentType::none;
};

struct TrackAttachmentMatch {
    double trace_distance = 0;
    TrackAttachmentType type = TrackAttachmentType::none;
};

struct TrackAttachmentCollection {
    Track owner_track;
    std::vector<TrackAttachmentSpan> spans;

    TrackAttachmentMatch find_span(TrackAttachmentSide const* mode, bool windowed, double position, double extent_scale, double range_length,
                                   double range_begin) const;
    void add_positions(Segment const* segment, std::vector<double> const& positions, TrackAttachmentType type, double extent, double offset);
    void add_segment_spans(engine::JobState* job_state, Segment const* segment, std::vector<TrackAttachmentRecord> const* records,
                           double piece_length, double piece_start);
    TrackAttachmentCollection(Track const* source_track, std::vector<TrackAttachmentRecord> const* records);
};

}
