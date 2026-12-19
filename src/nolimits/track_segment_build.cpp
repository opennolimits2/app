#include "nolimits/track_segment_build.hpp"

#include "engine/game_object.hpp"
#include "nolimits/brake_device.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/device.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/section.hpp"
#include "nolimits/track_attachment.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_modules.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/transport_device.hpp"

#include <memory>
#include <utility>
#include <vector>

namespace nolimits {

template <typename Info, auto build_slot>
void CoasterIntern::build_slot_block(engine::JobState* job_state, PathTable* table, Segment const* segment, Track const* track, TrackStyle* style,
                                       CoasterStyle* coaster_style, CoasterStyleSettings* settings, SlotRequest const& request,
                                       std::vector<double> const& positions, decltype(Info::shape) info_kind, Device* device) {
    Info info;
    info.reset();
    info.shape = info_kind;
    (style->*build_slot)(job_state, &info, &request);
    if (!info.lists.modules_path.text.empty()) {
        info.lists.module_lists.load(*job_state, style->core.data_folder, info.lists.modules_path, request.options);
    }
    for (auto const position : positions) {
        auto const distance = segment->advance_from_start(TrackTrace::center, false, position, 0.0);
        if (coaster_style->is_slot_excluded(segment, distance, info.tie_intersect_gap)) {
            continue;
        }
        engine::Matrix4x3rm<float> frame;
        track->single_precision_frame_at_distance(TrackTrace::center, distance, false, frame);
        place_slot_modules(job_state, table, track, style, segment, &frame, settings, distance, device, &info.lists);
    }
}

void CoasterIntern::build_segment_slot_objects(engine::JobState* job_state, PathTable* table, Segment const* segment, TrackSegmentBuildContext* context,
                                                 std::vector<TrackAttachmentRecord> const* attachment_records, double piece_length, double piece_start,
                                                 double piece_end, double accumulated_length) {
    auto* const coaster = owner_coaster;
    auto const* const track = segment->track();
    auto* const coaster_style = coaster->style.get();
    auto* const style = coaster_style->track_style.get();
    style->build_segment_meshes(job_state, table, segment, context, piece_length, piece_start, piece_end, accumulated_length);
    SegmentPlacementLayout layout;
    CoasterStyleSettings settings;
    auto const* const section = segment->section;
    auto const options = context->options;
    SlotRequest const request = {.section_settings = &section->settings, .options = options, .segment = segment};
    settings.assign(coaster->style_settings);
    segment->settings.apply_overrides(&settings);
    style->copy_mode_value(&settings, segment, false);
    auto const closed_circuit = track->is_closed_circuit();
    auto const track_length = track->trace_length(TrackTrace::center);
    style->build_segment_placement_layout(job_state, segment, closed_circuit, attachment_records, &layout, piece_start, piece_length,
                                          track_length);
    if (!layout.first_brake_positions.empty()) {
        build_slot_block<BrakeSlotBuildInfo, &TrackStyle::build_first_brake_slot>(job_state, table, segment, track, style, coaster_style, &settings,
                                                               request, layout.first_brake_positions, BrakeShape::friction_brake,
                                                               section->brake.get());
    }
    if (!layout.second_brake_positions.empty()) {
        build_slot_block<BrakeSlotBuildInfo, &TrackStyle::build_second_brake_slot>(job_state, table, segment, track, style, coaster_style, &settings,
                                                                request, layout.second_brake_positions, BrakeShape::static_eddy_brake,
                                                                section->brake.get());
    }
    if (!layout.first_transport_positions.empty()) {
        build_slot_block<TransportSlotBuildInfo, &TrackStyle::build_first_transport_slot>(job_state, table, segment, track, style, coaster_style, &settings,
                                                                       request, layout.first_transport_positions, TransportShape::friction_tire,
                                                                       section->transport.get());
    }
    if (!layout.second_transport_positions.empty()) {
        build_slot_block<TransportSlotBuildInfo, &TrackStyle::build_second_transport_slot>(job_state, table, segment, track, style, coaster_style,
                                                                        &settings, request, layout.second_transport_positions,
                                                                        TransportShape::lsm, section->transport.get());
    }
}

std::vector<std::pair<double, double>> PlacementSearch::collect_free_intervals() const {
    std::vector<std::pair<double, double>> result;
    auto interval_start = start;
    auto const search_end = end;
    if (!(search_end > interval_start)) {
        return result;
    }
    for (;;) {
        auto blocked_end = interval_start;
        for (auto const& block : blocked) {
            if (blocked_end < block.second && block.second > interval_start && block.first <= interval_start) {
                blocked_end = block.second;
            }
        }
        auto next = search_end;
        for (auto const& block : blocked) {
            auto const candidate = block.first < next ? block.first : next;
            next = block.first >= blocked_end ? candidate : next;
        }
        auto const limit = search_end < next ? search_end : next;
        if (!(limit > blocked_end)) {
            return result;
        }
        result.emplace_back(blocked_end, limit);
        interval_start = limit;
    }
}
}
