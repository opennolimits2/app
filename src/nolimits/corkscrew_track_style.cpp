#include "nolimits/corkscrew_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
void CorkscrewTrackStyle::place_connector(TrackMeshContext const* context, float offset) const {
    auto* const builder = context->builder;
    builder->push_matrix();
    builder->translate(0.0f, offset, 0.0f);
    place_path(context, "base:data/coasterstyles/corkscrew/double_spine_connector.lwo", ModelPlacementParameters());
    builder->pop_matrix();
}

void CorkscrewTrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto const previous_slot = context->previous_slot;
    auto const first_pair = context->current_slot;
    auto const second_pair = context->next_slot;
    auto const level = context->level;
    auto const level_is_zero = level == TrackMeshLevel::highest;
    auto const inverted = core.inverted;
    auto* const builder = context->builder;
    double sign = 1.0;
    if (inverted) {
        builder->push_matrix();
        builder->rotate_around_z(engine::radians(180.0f));
        sign = -1.0;
    }
    auto const offset = flyer_offset;
    auto const scaled_offset = sign * offset;
    auto const finish = [&] {
        if (inverted) {
            builder->pop_matrix();
        }
    };
    if (context->at_piece_start) {
        if (previous_slot != first_pair) {
            if (first_pair != 1 || (previous_slot | 2) != 2) {
                finish();
                return;
            }
            builder->push_matrix();
            builder->rotate_around_y(engine::radians(180.0f));
            builder->translate(0.0f, static_cast<float>(scaled_offset), 0.0f);
            place_path(context, "base:data/coasterstyles/corkscrew/double_spine_connector.lwo", ModelPlacementParameters());
            builder->pop_matrix();
            finish();
            return;
        }
        const_cast<TrackMeshContext*>(context)->place_vekoma_flyer_flange_pair(scaled_offset, first_pair, true);
        finish();
        return;
    }
    if (context->at_piece_end) {
        if (first_pair != second_pair) {
            if (first_pair != 1 || (second_pair | 2) != 2) {
                finish();
                return;
            }
            place_connector(context, static_cast<float>(scaled_offset));
            finish();
            return;
        }
        const_cast<TrackMeshContext*>(context)->place_vekoma_flyer_flange_pair(scaled_offset, first_pair, false);
        finish();
        return;
    }
    if (first_pair == 1) {
        if (level == TrackMeshLevel::high) {
            place_path(context, "base:data/coasterstyles/corkscrew/vekoma_double_spine_tie_good.lwo", ModelPlacementParameters());
        } else if (level != TrackMeshLevel::highest) {
            place_path(context, "base:data/coasterstyles/corkscrew/vekoma_double_spine_tie_norm.lwo", ModelPlacementParameters());
        } else {
            place_path(context, "base:data/coasterstyles/corkscrew/vekoma_double_spine_tie_best.lwo", ModelPlacementParameters());
        }
    } else if (level == TrackMeshLevel::medium) {
        place_path(context, "base:data/coasterstyles/corkscrew/vekoma_tie_norm.lwo", ModelPlacementParameters());
    } else if (level == TrackMeshLevel::high) {
        place_path(context, "base:data/coasterstyles/corkscrew/vekoma_tie_good.lwo", ModelPlacementParameters());
    } else if (level != TrackMeshLevel::highest) {
        place_path(context, "base:data/coasterstyles/corkscrew/vekoma_tie_poor.lwo", ModelPlacementParameters());
    } else {
        place_path(context, "base:data/coasterstyles/corkscrew/vekoma_tie_best.lwo", ModelPlacementParameters());
    }
    auto const style_id = this->style_id;
    auto const small_level = level == TrackMeshLevel::highest || level == TrackMeshLevel::high;
    if (context->anti_rollback && small_level) {
        ModelPlacementParameters parameters;
        parameters.places_bolts = level_is_zero;
        if (first_pair < 3) {
            if (style_id == TrackStyleId::vekoma_flyer) {
                place_path(context, "base:data/coasterstyles/corkscrew/tie_vekflyer_arb_mount.lwo", parameters);
            } else if (style_id == TrackStyleId::vekoma_slc) {
                place_path(context, "base:data/coasterstyles/corkscrew/tie_slc_arb_mount.lwo", parameters);
            } else {
                place_path(context, "base:data/coasterstyles/corkscrew/tie_corkscrew_arb_mount.lwo", parameters);
            }
        } else if (first_pair == 3 && style_id != TrackStyleId::vekoma_slc && style_id != TrackStyleId::vekoma_flyer) {
            place_path(context, "base:data/coasterstyles/corkscrew/tie_arrow_tt_lift_arb_mount.lwo", parameters);
        }
    }
    if (context->chain_lift && small_level) {
        ModelPlacementParameters parameters;
        parameters.places_bolts = level_is_zero;
        parameters.bolt_size = 0.017f;
        if (first_pair < 3) {
            if (style_id == TrackStyleId::vekoma_flyer) {
                place_path(context, "base:data/coasterstyles/corkscrew/tie_vekflyer_chain_mount.lwo", parameters);
            } else if (style_id == TrackStyleId::vekoma_slc) {
                place_path(context, "base:data/coasterstyles/corkscrew/tie_slc_chain_mount.lwo", parameters);
            } else {
                place_path(context, "base:data/coasterstyles/corkscrew/tie_corkscrew_chain_mount.lwo", parameters);
            }
        } else if (first_pair == 3 && style_id != TrackStyleId::vekoma_slc && style_id != TrackStyleId::vekoma_flyer) {
            place_path(context, "base:data/coasterstyles/corkscrew/tie_arrow_tt_lift_chain_mount.lwo", parameters);
        }
    }
    finish();
}

namespace {
constexpr float FLYER_TUBE_WIDTH = 0.161925f;

constexpr float FLYER_TUBE_OFFSET = 0.22f;

constexpr CrossTieFlag flyer_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::level_three | CrossTieFlag::ties_at_ends | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map | CrossTieFlag::skews_end_steps;

struct SwitchBuildPlan {
    bool skip_all = false;
    bool add_tubes = true;
    bool add_cross_ties = true;

    static SwitchBuildPlan of(Track const* track);
};

SwitchBuildPlan SwitchBuildPlan::of(Track const* track) {
    auto const* const special_track = track->special_track();
    if (special_track == nullptr) {
        return {};
    }
    auto const* const switch_track = special_track->as_switch_track();
    if (switch_track == nullptr) {
        return {};
    }
    auto const branch = track->branch_index();
    if (switch_track->motion != SwitchMotion::roll) {
        return {};
    }
    auto const first_branch = switch_track->first_branch_index;
    auto const second_branch = switch_track->second_branch_index;
    switch (switch_track->mirrored) {
    case SwitchTrackSides::straight_and_right: {
        auto const first_changed = first_branch != branch;
        auto const second_matches = switch_track->second_connection_index == branch || second_branch == branch;
        return {.skip_all = false, .add_tubes = !second_matches, .add_cross_ties = first_changed && !second_matches};
    }
    case SwitchTrackSides::straight_and_left: {
        auto const second_changed = second_branch != branch;
        auto const first_matches = switch_track->first_connection_index == branch || first_branch == branch;
        return {.skip_all = false, .add_tubes = !first_matches, .add_cross_ties = second_changed && !first_matches};
    }
    case SwitchTrackSides::left_and_right: {
        if (switch_track->first_connection_index == branch || switch_track->second_connection_index == branch) {
            return {.skip_all = true, .add_tubes = false, .add_cross_ties = false};
        }
        auto const unmatched = !(first_branch == branch || second_branch == branch);
        return {.skip_all = false, .add_tubes = unmatched, .add_cross_ties = unmatched};
    }
    default:
        return {};
    }
}
}

CorkscrewTrackStyle::CorkscrewTrackStyle(TrackStyleId track_style_id, bool positive_flyer_offset) : TrackStyle(track_style_id, 1.2191999999999998) {
    if (track_style_id == TrackStyleId::vekoma_slc) {
        load_style_file(engine::FilePath("vek_slc/trackstyle.xml"));
    } else if (track_style_id == TrackStyleId::vekoma_flyer) {
        load_style_file(engine::FilePath("vek_flyer/trackstyle.xml"));
    } else {
        load_style_file(engine::FilePath("corkscrew/trackstyle.xml"));
    }
    auto const offset = positive_flyer_offset ? 0.7874 : -0.7874;
    flyer_offset = offset;
    auto const track_width = core.track_width;
    auto const offset_single = static_cast<float>(offset);
    rail_points[0] = {.x = static_cast<float>(track_width * 0.5), .y = 0};
    rail_points[1] = {.x = 0, .y = offset_single};
    rail_points[2] = {.x = static_cast<float>(track_width * -0.5), .y = 0};
    rail_points[3] = {.x = 0.2f, .y = offset_single};
    rail_points[4] = {.x = -0.2f, .y = offset_single};
    core.reset_spine_types();
    core.set_spine_type(0, "Single Spine")->weight = 1.25f;
    core.set_spine_type(1, "Double Spine")->weight = 1.25f;
}

engine::Vector3<double> CorkscrewTrackStyle::center_offset(Segment const* segment, std::int32_t) const {
    auto const offset = mapped_slot(segment) == 3 ? -0x1.e978d4fdf3b65p-1 : -0.95;
    return {.x = 0, .y = !core.inverted ? offset : -offset, .z = 0};
}

void CorkscrewTrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t) const {
    auto const* const first_point = &rail_points[0];
    auto const* const last_point = &rail_points[2];
    engine::Vector2<float> const lowered = {.x = first_point->x, .y = rail_points[1].y};
    engine::Vector2<float> const raised = {.x = last_point->x, .y = rail_points[1].y};
    stack->add_line(first_point, &lowered);
    stack->add_line(&lowered, &raised);
    stack->add_line(&raised, last_point);
}

std::int32_t CorkscrewTrackStyle::has_feature(std::int32_t, Segment const*) const {
    return 0;
}

std::int32_t CorkscrewTrackStyle::plain_track_slot(Segment const* owner, std::int32_t requested) const {
    auto const* const first_track = owner->track();
    if (core.enabled_spine_type(static_cast<std::uint32_t>(requested)) == nullptr) {
        return 0;
    }
    if (first_track->special_track() != nullptr) {
        return 0;
    }
    auto const* const special_track = owner->track()->special_track();
    if (special_track == nullptr) {
        return requested;
    }
    auto const* const switch_track = special_track->as_switch_track();
    if (switch_track == nullptr) {
        return requested;
    }
    auto const branch = owner->track()->branch_index();
    if (switch_track->motion != SwitchMotion::roll) {
        return requested;
    }
    switch (switch_track->mirrored) {
    case SwitchTrackSides::straight_and_right:
        return switch_track->second_connection_index == branch ? -1 : requested;
    case SwitchTrackSides::straight_and_left:
        return switch_track->first_connection_index == branch ? -1 : requested;
    case SwitchTrackSides::left_and_right:
        if (switch_track->first_connection_index == branch || switch_track->second_connection_index == branch) {
            return -1;
        }
        return requested;
    default:
        return requested;
    }
}

void CorkscrewTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module("base:data/coasterstyles/misc/corkscrew_brake");
    if (core.inverted) {
        entry.transform.set_rotation_around_z(engine::radians(180.0f));
    }
    apply_brake_consts(info, "corkscrew", FIRST_BRAKE_TYPE_NAME);
}

void CorkscrewTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "corkscrew", SECOND_BRAKE_TYPE_NAME);
    if (core.inverted) {
        apply_brake_consts(info, "vek_slc", SECOND_BRAKE_TYPE_NAME);
    }
}

void CorkscrewTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module("base:data/coasterstyles/misc/corkscrew_wheel");
    if (core.inverted) {
        entry.transform.set_rotation_around_z(engine::radians(180.0f));
    }
    apply_transport_consts(info, "corkscrew", FIRST_TRANSPORT_TYPE_NAME);
}

void CorkscrewTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module("base:data/coasterstyles/misc/15miscLIM");
    if (core.inverted) {
        entry.transform.set_rotation_around_z(engine::radians(180.0f));
    }
    entry.transform.translate_locally(0.0f, -0.43f, 0.0f);
    apply_transport_consts(info, "corkscrew", SECOND_TRANSPORT_TYPE_NAME);
}

void CorkscrewTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                 TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                 double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto const radius = !core.inverted ? 0.06731f : 0.0635f;
    auto const add_tube = [&](TubeFlag flags_value, float tube_radius, float width, float third_scale) {
        auto flags = flags_value;
        lod_set.set().add_tube_lods(job_state, table, track, context, &flags, piece_length, piece_start, piece_end, tube_radius, width, third_scale,
                                    0.0, 0.0);
    };
    add_tube(TubeFlag::mirrored_rail, radius, static_cast<float>(core.track_width * -0.5), 0.0f);
    add_tube(TubeFlag::rail, radius, static_cast<float>(core.track_width * 0.5), 0.0f);
    auto const plan = SwitchBuildPlan::of(track);
    if (plan.skip_all) {
        track->attach_lod_set(job_state, table, &lod_set.set());
        return;
    }
    if (plan.add_tubes) {
        auto slot_flags = context->next_slot == -1 ? TubeFlag::spine | TubeFlag::end_cap : TubeFlag::spine;
        if (context->previous_slot == -1) {
            slot_flags |= TubeFlag::start_cap;
        }
        auto const third_scale = static_cast<float>(flyer_offset);
        if (context->current_slot == 1) {
            add_tube(slot_flags, FLYER_TUBE_WIDTH, -FLYER_TUBE_OFFSET, third_scale);
            add_tube(slot_flags, FLYER_TUBE_WIDTH, FLYER_TUBE_OFFSET, third_scale);
        } else {
            add_tube(slot_flags, FLYER_TUBE_WIDTH, 0.0f, third_scale);
        }
    }
    if (plan.add_cross_ties) {
        auto const weight = spine_weight(segment);
        auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
        auto cross_tie_flags = flyer_cross_tie_flags;
        segment_object->add_cross_ties(job_state, table, track,
                                       const_cast<Segment*>(segment), context, &cross_tie_flags, nullptr, piece_length, piece_start,
                                       piece_end, static_cast<double>(weight), 0.0);
    }
    track->attach_lod_set(job_state, table, &lod_set.set());
}

engine::Vector2<float> const*CorkscrewTrackStyle::rail_position(std::uint32_t index, std::int32_t slot) const {
    if (slot == 1) {
        switch (index) {
        case 0:
            return &rail_points[0];
        case 1:
            return &rail_points[3];
        case 2:
            return &rail_points[4];
        case 3:
            return &rail_points[2];
        default:
            return nullptr;
        }
    }
    switch (index) {
    case 0:
        return &rail_points[0];
    case 1:
        return &rail_points[1];
    case 2:
        return &rail_points[2];
    default:
        return nullptr;
    }
}
}
