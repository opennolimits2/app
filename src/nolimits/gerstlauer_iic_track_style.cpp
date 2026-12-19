#include "nolimits/gerstlauer_iic_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr CrossTieFlag cross_tie_flags_iic = CrossTieFlag::level_one | CrossTieFlag::level_zero_color_map | CrossTieFlag::level_one_texture;

constexpr CrossTieFlag cross_tie_flags_iic_single = CrossTieFlag::level_one | CrossTieFlag::odd_step_count | CrossTieFlag::level_zero_color_map | CrossTieFlag::level_one_texture;
}

engine::Vector3<double> GerstlauerIICTrackStyle::center_offset(Segment const* segment, std::int32_t slot) const {
    auto const inner = slot == 2 ? 0.94 : 0.88;
    return {.x = 0, .y = mapped_slot(segment) == 0 ? inner : 0.1, .z = 0};
}

void GerstlauerIICTrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const {
    add_rail_lines(stack, slot, slot != 1);
}

std::int32_t GerstlauerIICTrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    if (requested == 1) {
        return 1;
    }
    return segment->infinity_mapped_slot();
}

void GerstlauerIICTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "gerst_iic", FIRST_BRAKE_TYPE_NAME);
}

void GerstlauerIICTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "gerst_iic", SECOND_TRANSPORT_TYPE_NAME);
}

void GerstlauerIICTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                     TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                     double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto const add_tube = [&](TubeFlag flags_value, float width, float third_scale) {
        auto flags = flags_value;
        lod_set.set().add_tube_lods(job_state, table, track, context, &flags, piece_length, piece_start, piece_end, 0.08f, width,
                                    third_scale, 0.0, 0.0);
    };
    auto const add_cross_ties = [&](CrossTieFlag flags_value, double scale) {
        auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
        auto flags = flags_value;
        segment_object->add_cross_ties(job_state, table, track,
                                       const_cast<Segment*>(segment), context, &flags, nullptr, piece_length, piece_start, piece_end,
                                       scale * 0.9, 0.0);
    };
    add_tube(TubeFlag::rail, static_cast<float>(core.track_width * -0.5), 0.0f);
    add_tube(TubeFlag::mirrored_rail, static_cast<float>(core.track_width * 0.5), 0.0f);
    if (mapped_slot(segment) != 0) {
        add_cross_ties(cross_tie_flags_iic, segment->tie_spacing_factor());
    } else {
        add_tube(context->end_flags(), 0.0f, 0.8f);
        add_cross_ties(cross_tie_flags_iic_single, segment->tie_spacing_factor());
    }
    track->attach_lod_set(job_state, table, &lod_set.set());
}

GerstlauerIICTrackStyle::GerstlauerIICTrackStyle() : TrackStyle(TrackStyleId::gerstlauer_iic, 1.0) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("base:data/coasterstyles/gerst_iic/iic_trackstyle.xml"));
    chain.antiroll_skip_left_when_tire = true;
    chain.antiroll_skip_right_when_tire = true;
    rail_points[0] = {.x = -0.5f, .y = 0.0f};
    rail_points[1] = {.x = 0.5f, .y = 0.0f};
    rail_points[2] = {.x = 0.0f, .y = 0.8f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(1, "2 Pipe");
    spine_type->kind = RailConnectorPlacementType::gerstlauer_iic_two_tube;
    spine_type->weight = 0.9f;
    spine_type = core.set_spine_type(0, "3 Pipe");
    spine_type->kind = RailConnectorPlacementType::gerstlauer_iic_three_tube;
    spine_type->weight = 0.9f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::gerstlauer_iic_two_tube, 1.8, 0.18, 0.0);
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::gerstlauer_iic_three_tube, 1.8, 0.28, 0.0);
}
}
