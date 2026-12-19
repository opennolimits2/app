#include "nolimits/track_attachment.hpp"

#include "nolimits/base_track.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/option_names.hpp"
#include "nolimits/section.hpp"
#include "nolimits/track_segment_build.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
namespace {
bool includes(TrackAttachmentSide mode, TrackAttachmentSide side) {
    return (static_cast<std::uint32_t>(mode) & static_cast<std::uint32_t>(side)) != 0;
}

bool is_tie_side_type(TrackAttachmentType type) {
    return type == TrackAttachmentType::brake_tie_gap || type == TrackAttachmentType::transport_tie_gap ||
           type == TrackAttachmentType::rail_connector_tie_gap;
}

bool is_catwalk_side_type(TrackAttachmentType type) {
    return type == TrackAttachmentType::brake_catwalk_gap || type == TrackAttachmentType::transport_catwalk_gap ||
           type == TrackAttachmentType::rail_connector_catwalk_gap;
}

bool accepts_windowed_type(TrackAttachmentSide mode, TrackAttachmentType type) {
    if (is_tie_side_type(type)) {
        return includes(mode, TrackAttachmentSide::ties);
    }
    if (is_catwalk_side_type(type)) {
        return includes(mode, TrackAttachmentSide::catwalks);
    }
    return false;
}

bool accepts_unwindowed_type(TrackAttachmentSide mode, TrackAttachmentType type) {
    if (includes(mode, TrackAttachmentSide::catwalks)) {
        if (includes(mode, TrackAttachmentSide::ties)) {
            return type != TrackAttachmentType::none && type <= TrackAttachmentType::rail_connector_catwalk_gap;
        }
        return is_catwalk_side_type(type);
    }
    return includes(mode, TrackAttachmentSide::ties) && is_tie_side_type(type);
}
}

TrackAttachmentMatch TrackAttachmentCollection::find_span(TrackAttachmentSide const* mode_pointer, bool windowed, double position, double extent_scale,
                                                          double range_length, double range_begin) const {
    if (spans.empty()) {
        return {};
    }
    auto const mode = *mode_pointer;
    auto const within_extent = [&](TrackAttachmentSpan const& span) {
        return owner_track.shortest_trace_distance(TrackTrace::center, span.trace_distance, position) < extent_scale * 0.5 + span.half_extent;
    };
    if (!windowed) {
        for (auto const& span : spans) {
            if (accepts_unwindowed_type(mode, span.type) && within_extent(span)) {
                return {.trace_distance = span.trace_distance, .type = span.type};
            }
        }
        return {};
    }
    auto const upper = range_length + range_begin;
    auto wrapped = false;
    auto lower = 0.0;
    if (owner_track.is_closed_circuit()) {
        auto const length = owner_track.trace_length(TrackTrace::center);
        wrapped = upper > length;
        lower = wrapped ? upper - length : 0.0;
    }
    if (!wrapped) {
        lower = range_begin;
    }
    for (auto const& span : spans) {
        if (span.trace_distance > upper || span.trace_distance < lower) {
            continue;
        }
        if (accepts_windowed_type(mode, span.type) && within_extent(span)) {
            return {.trace_distance = span.trace_distance, .type = span.type};
        }
    }
    return {};
}

TrackAttachmentCollection::TrackAttachmentCollection(Track const* source_track, std::vector<TrackAttachmentRecord> const* records)
    : owner_track(*source_track) {
    auto const* const base_track = owner_track.base_track;
    for (auto const& record : *records) {
        if (static_cast<void const*>(record.track) != static_cast<void const*>(base_track)) {
            continue;
        }
        if (!(record.tie_intersection_length <= 0.0) || !(record.brake_and_transport_intersection_length <= 0.0) || !(record.catwalk_intersection_length <= 0.0)) {
            if (record.tie_intersection_length > 0.0) {
                spans.push_back(
                    {.half_extent = record.tie_intersection_length * 0.5, .trace_distance = record.trace_distance, .type = TrackAttachmentType::rail_connector_tie_gap});
            }
            if (record.catwalk_intersection_length > 0.0) {
                spans.push_back(
                    {.half_extent = record.catwalk_intersection_length * 0.5, .trace_distance = record.trace_distance, .type = TrackAttachmentType::rail_connector_catwalk_gap});
            }
        }
    }
}

void TrackAttachmentCollection::add_positions(Segment const* segment, std::vector<double> const& positions, TrackAttachmentType type, double extent,
                                              double offset) {
    auto const half_extent = extent * 0.5;
    for (auto const position : positions) {
        auto const trace_distance = segment->advance_from_start(TrackTrace::center, false, offset + position, 0.0);
        spans.push_back({.half_extent = half_extent, .trace_distance = trace_distance, .type = type});
    }
}

void TrackAttachmentCollection::add_segment_spans(engine::JobState* job_state, Segment const* segment,
                                                  std::vector<TrackAttachmentRecord> const* records, double piece_length, double piece_start) {
    auto const* const track = segment->track();
    auto const* const section = segment->section;
    auto const* const coaster = segment->coaster;
    auto* const style = coaster->style->track_style.get();
    OptionNames options;
    coaster->collect_options(&options);
    SlotRequest const request = {.section_settings = &section->settings, .options = &options, .segment = segment};
    BrakeSlotBuildInfo first_brake_info;
    first_brake_info.reset();
    first_brake_info.shape = BrakeShape::friction_brake;
    style->build_first_brake_slot(job_state, &first_brake_info, &request);
    BrakeSlotBuildInfo second_brake_info;
    second_brake_info.reset();
    second_brake_info.shape = BrakeShape::static_eddy_brake;
    style->build_second_brake_slot(job_state, &second_brake_info, &request);
    TransportSlotBuildInfo first_transport_info;
    first_transport_info.reset();
    first_transport_info.shape = TransportShape::friction_tire;
    style->build_first_transport_slot(job_state, &first_transport_info, &request);
    TransportSlotBuildInfo second_transport_info;
    second_transport_info.reset();
    second_transport_info.shape = TransportShape::lsm;
    style->build_second_transport_slot(job_state, &second_transport_info, &request);
    auto const any_extent = first_brake_info.tie_intersect_gap > 0.0 || first_brake_info.catwalks_up_intersect_gap > 0.0 ||
                            second_brake_info.tie_intersect_gap > 0.0 || second_brake_info.catwalks_up_intersect_gap > 0.0 ||
                            first_transport_info.tie_intersect_gap > 0.0 || first_transport_info.catwalks_up_intersect_gap > 0.0 ||
                            second_transport_info.tie_intersect_gap > 0.0 || second_transport_info.catwalks_up_intersect_gap > 0.0;
    if (!any_extent) {
        return;
    }
    SegmentPlacementLayout layout;
    auto const closed_circuit = track->is_closed_circuit();
    auto const track_length = track->trace_length(TrackTrace::center);
    style->build_segment_placement_layout(job_state, segment, closed_circuit, records, &layout, piece_start, piece_length, track_length);
    if (first_brake_info.tie_intersect_gap != 0.0) {
        add_positions(segment, layout.first_brake_positions, TrackAttachmentType::brake_tie_gap, first_brake_info.tie_intersect_gap,
                      first_brake_info.tie_intersect_offset);
    }
    if (first_brake_info.catwalks_up_intersect_gap != 0.0) {
        add_positions(segment, layout.first_brake_positions, TrackAttachmentType::brake_catwalk_gap, first_brake_info.catwalks_up_intersect_gap, 0.0);
    }
    if (second_brake_info.tie_intersect_gap != 0.0) {
        add_positions(segment, layout.second_brake_positions, TrackAttachmentType::brake_tie_gap, second_brake_info.tie_intersect_gap,
                      second_brake_info.tie_intersect_offset);
    }
    if (second_brake_info.catwalks_up_intersect_gap != 0.0) {
        add_positions(segment, layout.second_brake_positions, TrackAttachmentType::brake_catwalk_gap, second_brake_info.catwalks_up_intersect_gap, 0.0);
    }
    if (first_transport_info.tie_intersect_gap != 0.0) {
        add_positions(segment, layout.first_transport_positions, TrackAttachmentType::transport_tie_gap, first_transport_info.tie_intersect_gap,
                      first_transport_info.tie_intersect_offset);
    }
    if (first_transport_info.catwalks_up_intersect_gap != 0.0) {
        add_positions(segment, layout.first_transport_positions, TrackAttachmentType::transport_catwalk_gap,
                      first_transport_info.catwalks_up_intersect_gap, 0.0);
    }
    if (second_transport_info.tie_intersect_gap != 0.0) {
        add_positions(segment, layout.second_transport_positions, TrackAttachmentType::transport_tie_gap, second_transport_info.tie_intersect_gap,
                      second_transport_info.tie_intersect_offset);
    }
    if (second_transport_info.catwalks_up_intersect_gap != 0.0) {
        add_positions(segment, layout.second_transport_positions, TrackAttachmentType::transport_catwalk_gap,
                      second_transport_info.catwalks_up_intersect_gap, 0.0);
    }
}
}
