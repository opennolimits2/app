#include "nolimits/gerstlauer1200_infinity_track_style.hpp"

#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/gerstlauer1200_track_style.hpp"
#include "nolimits/gerstlauer800_track_style.hpp"
#include "nolimits/gerstlauer_airtime_track_style.hpp"
#include "nolimits/gerstlauer_iic_track_style.hpp"
#include "nolimits/gerstlauer_track_mesh_options.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace nolimits {

namespace {

constexpr float MODULE_SCALE = 0.8333333f;
constexpr float INFINITY_TIRE_LIFT = -0.1f;

engine::Vector2<float> const*rail_position_limited(std::array<engine::Vector2<float>, 3> const& rail_points, std::uint32_t index, std::uint32_t last) {
    if (index > last) {
        return nullptr;
    }
    return &rail_points[index];
}

}

engine::Vector2<float> const*Gerstlauer1200TrackStyle::rail_position(std::uint32_t index, std::int32_t slot) const {
    auto const wide = slot == 2 || slot == 5 || slot == 6;
    return rail_position_limited(rail_points, index, wide ? 2 : 1);
}

engine::Vector2<float> const*Gerstlauer800TrackStyle::rail_position(std::uint32_t index, std::int32_t slot) const {
    return rail_position_limited(rail_points, index, slot == 1 ? 2 : 1);
}

engine::Vector2<float> const*GerstlauerIICTrackStyle::rail_position(std::uint32_t index, std::int32_t slot) const {
    return rail_position_limited(rail_points, index, slot == 1 ? 1 : 2);
}

void GerstlauerIICTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    auto& first_entry = info->lists.add_module("base:data/coasterstyles/gerst_infinity/gerst_IC_magbrake_dynamic");
    first_entry.transform.rotate_locally_around_z(engine::radians(180.0f));
    first_entry.transform.scale_rotation(MODULE_SCALE);
    auto& second_entry = info->lists.add_module("base:data/coasterstyles/gerst_infinity/gerst_IC_magbrake_dynamic");
    second_entry.transform.translate_locally(-0.39f, 0.0f, 0.0f);
    second_entry.transform.rotate_locally_around_z(engine::radians(180.0f));
    second_entry.transform.scale_rotation(MODULE_SCALE);
    apply_brake_consts(info, "gerst_iic", SECOND_BRAKE_TYPE_NAME);
}

void GerstlauerIICTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module("base:data/coasterstyles/gerst_infinity/gerst_IC_frictiontire");
    entry.lift_identity(INFINITY_TIRE_LIFT);
    entry.transform.rotate_locally_around_z(engine::radians(180.0f));
    entry.transform.scale_rotation(0.96f);
    apply_transport_consts(info, "gerst_iic", FIRST_TRANSPORT_TYPE_NAME);
}

engine::Vector2<float> const*GerstlauerAirtimeTrackStyle::rail_position(std::uint32_t index, std::int32_t slot) const {
    return rail_position_limited(rail_points, index, slot == 0 ? 2 : 1);
}

void GerstlauerAirtimeTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module("base:data/coasterstyles/gerst_infinity/gerst_IC_magbrake_dynamic");
    entry.transform.translate_locally(0.18f, 0.0f, 0.0f);
    entry.transform.scale_rotation(MODULE_SCALE);
    apply_brake_consts(info, "gerst_ac", SECOND_BRAKE_TYPE_NAME);
}

void Gerstlauer1200InfinityTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module("base:data/coasterstyles/gerst_infinity/gerst_IC_frictiontire");
    entry.lift_identity(INFINITY_TIRE_LIFT);
    apply_transport_consts(info, "gerst_1200inf", FIRST_TRANSPORT_TYPE_NAME);
}

namespace {

constexpr float DROP_TUBE_RADIUS = 0.08f;
constexpr float DROP_TUBE_THIRD_SCALE = -0.725f;
constexpr double DROP_EXTENT_SHRINK = -0.2;
constexpr double AIRTIME_EXTENT_SHRINK = -0.1;
constexpr CrossTieFlag drop_cross_tie_flags_single = CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::allows_two_steps | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;
constexpr CrossTieFlag drop_cross_tie_flags_other = CrossTieFlag::level_one | CrossTieFlag::allows_two_steps | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;
constexpr CrossTieFlag drop_cross_tie_flags_ends =
    CrossTieFlag::level_one | CrossTieFlag::odd_step_count | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map | CrossTieFlag::level_one_texture;
constexpr CrossTieFlag airtime_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::odd_step_count | CrossTieFlag::level_zero_color_map | CrossTieFlag::level_one_texture;

struct ExtentPair {
    double first;
    double second;
};

ExtentPair read_back_extents(GerstlauerTrackMeshOptions const& options, double weight) {
    auto const doubled = weight + weight;
    auto const first_limit = doubled < options.first_extent ? doubled : options.first_extent;
    auto const second_limit = doubled < options.second_extent ? doubled : options.second_extent;
    return {.first = !options.first_extent_set ? weight : first_limit,
            .second = !options.second_extent_set ? weight : second_limit};
}

}

void Gerstlauer1200TrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                      TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                      double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto const add_tube = [&](TubeFlag flags_value, float width, float third_scale, TrackSegmentBuildContext const* tube_context) {
        auto flags = flags_value;
        lod_set.set().add_tube_lods(job_state, table, track, tube_context, &flags, piece_length, piece_start, piece_end, DROP_TUBE_RADIUS, width,
                                    third_scale, 0.0, 0.0);
    };
    add_tube(TubeFlag::rail, static_cast<float>(core.track_width * -0.5), 0.0f, context);
    add_tube(TubeFlag::mirrored_rail, static_cast<float>(core.track_width * 0.5), 0.0f, context);
    auto const weight = spine_weight(segment);
    GerstlauerTrackMeshOptions options;
    auto const weight_value = static_cast<double>(weight);
    auto const add_cross_ties = [&](CrossTieFlag flags_value, engine::BaseObject* cross_tie_options) {
        auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
        auto flags = flags_value;
        segment_object->add_cross_ties(job_state, table, track,
                                       const_cast<Segment*>(segment), context, &flags, cross_tie_options, piece_length, piece_start,
                                       piece_end, weight_value, 0.0);
    };
    if (mapped_slot(segment) == 2) {
        add_tube(context->end_flags(), 0.0f, DROP_TUBE_THIRD_SCALE, context);
        add_cross_ties(drop_cross_tie_flags_single, nullptr);
    } else if (auto const mapped = mapped_slot(segment); 5 <= mapped && mapped <= 6) {
        add_cross_ties(drop_cross_tie_flags_ends, &options);
        auto const extents = read_back_extents(options, weight_value);
        auto const flags = context->end_flags();
        TrackSegmentBuildContext copy(*context);
        if (copy.previous_slot < 5 || copy.previous_slot > 6) {
            copy.end_extents.first_lateral = std::fmax(extents.first + DROP_EXTENT_SHRINK, 0.0);
        }
        if (copy.next_slot < 5 || copy.next_slot > 6) {
            copy.end_extents.second_lateral = std::fmax(extents.second + DROP_EXTENT_SHRINK, 0.0);
        }
        add_tube(flags, 0.0f, DROP_TUBE_THIRD_SCALE, &copy);
    } else {
        add_cross_ties(drop_cross_tie_flags_other, nullptr);
    }
    track->attach_lod_set(job_state, table, &lod_set.set());
}

void GerstlauerAirtimeTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                         TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                         double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto const add_tube = [&](TubeFlag flags_value, float width, float third_scale, TrackSegmentBuildContext const* tube_context) {
        auto flags = flags_value;
        lod_set.set().add_tube_lods(job_state, table, track, tube_context, &flags, piece_length, piece_start, piece_end, DROP_TUBE_RADIUS, width,
                                    third_scale, 0.0, 0.0);
    };
    add_tube(TubeFlag::rail, static_cast<float>(core.track_width * -0.5), 0.0f, context);
    add_tube(TubeFlag::mirrored_rail, static_cast<float>(core.track_width * 0.5), 0.0f, context);
    auto const weight = spine_weight(segment);
    GerstlauerTrackMeshOptions options;
    auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
    auto const weight_value = static_cast<double>(weight);
    auto cross_tie_flags = airtime_cross_tie_flags;
    segment_object->add_cross_ties(job_state, table, track,
                                   const_cast<Segment*>(segment), context, &cross_tie_flags, &options,
                                   piece_length, piece_start, piece_end, weight_value, 0.0);
    auto const extents = read_back_extents(options, weight_value);
    if (mapped_slot(segment) == 0) {
        auto const flags = context->end_flags();
        TrackSegmentBuildContext copy(*context);
        if (copy.previous_slot != 0) {
            copy.end_extents.first_lateral = std::fmax(extents.first + AIRTIME_EXTENT_SHRINK, 0.0);
        }
        if (copy.next_slot != 0) {
            copy.end_extents.second_lateral = std::fmax(extents.second + AIRTIME_EXTENT_SHRINK, 0.0);
        }
        add_tube(flags, 0.0f, -0.8f, &copy);
    }
    track->attach_lod_set(job_state, table, &lod_set.set());
}

}
