#include "nolimits/band_m_track_style.hpp"

#include "nolimits/box_spine_settings.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/section.hpp"
#include "nolimits/section_devices.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transfer_table_special_track.hpp"

#include <array>

namespace nolimits {
namespace {
constexpr CrossTieFlag swing_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;
}

template <SwitchTrackSpecialTrack const* (TrackSegmentBuildContext::*target)() const, void const* (TrackSegmentBuildContext::*secondary)() const>
BandMTrackStyle::EndShape BandMTrackStyle::end_shape(TrackSegmentBuildContext const* context) {
    EndShape shape;
    if ((context->*target)() != nullptr) {
        auto const* const switch_track = (context->*target)();
        shape.swing = switch_track->motion == SwitchMotion::swing;
        shape.shift = switch_track->motion == SwitchMotion::shift;
        return shape;
    }
    shape.secondary_present = (context->*secondary)() != nullptr;
    return shape;
}

void BandMTrackStyle::add_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment, TrackSegmentBuildContext* context,
                                           BoxSpineSettings* settings, double piece_length, double piece_start, double piece_end, double, float radius,
                                           float track_width, float segment_spacing, bool odd_step_ties) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    BandMTrackStyle::CrossTieParams options;
    auto const mirrored = settings->mirrored;
    auto const style_id = track->coaster()->style->track_style->style_id;
    auto current = current_kind(context->current_slot, mirrored);
    auto previous = neighbor_kind(context->previous_slot, mirrored);
    auto next = neighbor_kind(context->next_slot, mirrored);
    options.current_kind = current;
    options.previous_kind = previous;
    options.next_kind = next;
    auto const branch_index = track->branch_index();
    auto const previous_shape =
        end_shape<&TrackSegmentBuildContext::previous_switch_track, &TrackSegmentBuildContext::previous_special_track_virtual_11>(context);
    if (context->previous_section_devices.has_any() || previous_shape.secondary_present) {
        previous = override_kind(mirrored, style_id);
    } else if (previous_shape.swing) {
        previous = 2;
    } else if (previous_shape.shift) {
        previous = shift_kind(style_id);
    }
    options.previous_kind = previous;
    auto const* const special_track = track->special_track();
    auto swing_switch = false;
    auto uses_track = false;
    auto is_exit_connection_track = false;
    auto current_shift = false;
    auto is_entry_connection_track = false;
    if (special_track != nullptr) {
        auto* const switch_track = special_track->as_switch_track();
        if (switch_track != nullptr) {
            current_shift = switch_track->motion == SwitchMotion::shift;
            if (switch_track->motion == SwitchMotion::swing) {
                uses_track = switch_track->uses_track(track);
                is_exit_connection_track = switch_track->is_exit_connection_track(track);
                is_entry_connection_track = switch_track->is_entry_connection_track(track);
                swing_switch = true;
            }
        }
    }
    auto const secondary_present =
        special_track != nullptr && special_track->as_transfer_table_special_track() != nullptr;
    auto combined = false;
    if (context->section_devices.has_any() || secondary_present) {
        current = override_kind(mirrored, style_id);
        combined = !mirrored && style_id == TrackStyleId::band_m_wing;
    } else if (swing_switch) {
        current = 2;
    } else if (current_shift) {
        current = shift_kind(style_id);
    }
    options.current_kind = current;
    auto const next_shape =
        end_shape<&TrackSegmentBuildContext::next_switch_track, &TrackSegmentBuildContext::next_special_track_virtual_11>(context);
    if (context->next_section_devices.has_any() || next_shape.secondary_present) {
        next = override_kind(mirrored, style_id);
    } else if (next_shape.swing) {
        next = 2;
    } else if (next_shape.shift) {
        next = shift_kind(style_id);
    }
    options.next_kind = next;
    if ((current & 0xfe) == 2) {
        options.current_lowered = 1;
    }
    if ((previous & 0xfe) == 2) {
        options.previous_lowered = 1;
    }
    if ((next & 0xfe) == 2) {
        options.next_lowered = 1;
    }
    if ((current & 0xfe) == 6) {
        options.lift = 1;
        if (combined) {
            options.lift_every_step = 1;
        }
    }
    if (context->chain_lift || context->anti_rollback) {
        options.chain_lift = true;
    }
    if (swing_switch) {
        settings->extends_to_open_start = true;
        settings->extends_to_open_end = true;
    }
    if (previous_shape.swing) {
        settings->extends_to_open_start = true;
    }
    if (next_shape.swing) {
        settings->extends_to_open_end = true;
    }
    auto const outside_swing = !swing_switch || uses_track;
    auto const any = outside_swing || is_exit_connection_track;
    auto const base_flags = odd_step_ties ? swing_cross_tie_flags | CrossTieFlag::odd_step_count : swing_cross_tie_flags;
    auto const outside_flags = outside_swing ? base_flags : base_flags | CrossTieFlag::skips_first_step;
    auto const inside_flags = is_entry_connection_track ? base_flags | CrossTieFlag::skips_last_step : base_flags;
    auto factory_flags = any ? outside_flags : inside_flags;
    if (!uses_track) {
        if (!(((current & 0xfffffffe) & 0xff) != 6 || combined)) {
            factory_flags |= CrossTieFlag::odd_step_count;
            settings->even_segment_count = true;
            segment_spacing = 1.0f;
        }
        auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
        auto const spacing = static_cast<double>(segment_spacing);
        BoxSpineSettings settings_copy = *settings;
        segment_object->add_band_m_box_spines(job_state, table, track, context, &settings_copy,
                                              previous, current, piece_length, piece_start,
                                              piece_end, spacing, next);
        auto* const cross_tie_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
        cross_tie_object->add_cross_ties(job_state, table, track,
                                         const_cast<Segment*>(segment), context, &factory_flags, &options, piece_length, piece_start, piece_end,
                                         spacing, 0.0);
    }
    auto first_tube_flags = TubeFlag::rail;
    lod_set.set().add_tube_lods(job_state, table, track, context, &first_tube_flags, piece_length, piece_start, piece_end, radius,
                                track_width * -0.5f, 0.0f, 0.0, 0.0);
    auto second_tube_flags = TubeFlag::mirrored_rail;
    lod_set.set().add_tube_lods(job_state, table, track, context, &second_tube_flags, piece_length, piece_start, piece_end, radius,
                                track_width * 0.5f, 0.0f, 0.0, 0.0);
    track->attach_lod_set(job_state, table, &lod_set.set());
    if (!uses_track) {
        return;
    }
    TrackLodSetScope second_lod_set(false);
    auto const* const second_special_track = track->special_track();
    auto const original_state = second_special_track->state;
    if (original_state != branch_index) {
        settings->inset = true;
    }
    const_cast<NLSpecialTrack*>(track->special_track())->set_state(branch_index, true);
    auto* const second_segment_object = static_cast<FinalRenderSegment*>(second_lod_set.set().shared_object());
    auto const spacing = static_cast<double>(segment_spacing);
    BoxSpineSettings second_settings_copy = *settings;
    second_segment_object->add_band_m_box_spines(job_state, table, track, context, &second_settings_copy,
                                                 options.previous_kind, options.current_kind, piece_length, piece_start, piece_end, spacing, options.next_kind);
    track->attach_lod_set(job_state, table, &second_lod_set.set());
    const_cast<NLSpecialTrack*>(track->special_track())->set_state(original_state, true);
}
}
