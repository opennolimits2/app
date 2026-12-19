#include "nolimits/zamperla_thunderbolt1300_track_style.hpp"

#include "engine/base_object.hpp"
#include "engine/file_path.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
engine::Vector3<double> ZamperlaThunderbolt1300TrackStyle::center_offset(Segment const* segment, std::int32_t) const {
    return constant_center_offset(mapped_slot(segment) == 1 ? -0x1.99999ap-4 : -0.5);
}

std::int32_t ZamperlaThunderbolt1300TrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    auto result = static_cast<std::uint32_t>(requested) < 2 ? requested : 0;
    if (segment->track()->special_track() != nullptr) {
        auto const* const special_track = segment->track()->special_track();
        if (special_track->as_switch_track() != nullptr) {
            result = 1;
        }
    }
    auto const* const section = segment->section;
    auto const magnetic = section->has_magnetic_brakes();
    auto const tires = section->has_friction_tires();
    return (tires || magnetic) ? 1 : result;
}

void ZamperlaThunderbolt1300TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("zthunder_friction_brake"));
    apply_brake_consts(info, "zamp_thunder", FIRST_BRAKE_TYPE_NAME);
}

void ZamperlaThunderbolt1300TrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("zthunder_mag_brake"));
    apply_brake_consts(info, "zamp_thunder", SECOND_BRAKE_TYPE_NAME);
}

void ZamperlaThunderbolt1300TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("zthunder_friction_tire"));
    apply_transport_consts(info, "zamp_thunder", FIRST_TRANSPORT_TYPE_NAME);
}

void ZamperlaThunderbolt1300TrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("zthunder_LIM"));
    apply_transport_consts(info, "zamp_thunder", SECOND_TRANSPORT_TYPE_NAME);
}

namespace {
constexpr float THUNDERBOLT_TUBE_RADIUS = 0.08f;

constexpr CrossTieFlag thunderbolt_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::ties_at_ends | CrossTieFlag::allows_two_steps | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map | CrossTieFlag::skews_end_steps;

struct ZamperlaThunderboltCrossTieUserObj : engine::BaseObject {};
}

void ZamperlaThunderbolt1300TrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                               TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                               double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto const add_tube = [&](TubeFlag flags_value, float radius, float width, float third_scale) {
        auto flags = flags_value;
        lod_set.set().add_tube_lods(job_state, table, track, context, &flags, piece_length, piece_start, piece_end, radius, width, third_scale,
                                    0.0, 0.0);
    };
    add_tube(TubeFlag::rail, THUNDERBOLT_TUBE_RADIUS, static_cast<float>(core.track_width * -0.5), 0.0f);
    add_tube(TubeFlag::mirrored_rail, THUNDERBOLT_TUBE_RADIUS, static_cast<float>(core.track_width * 0.5), 0.0f);
    if (context->current_slot == 0) {
        auto flags = context->previous_slot == 0 ? TubeFlag::spine : TubeFlag::spine | TubeFlag::start_cap;
        if (context->next_slot != 0) {
            flags |= TubeFlag::end_cap;
        }
        add_tube(flags, 0.2f, 0.0f, -0.45f);
    }
    auto const weight = spine_weight(segment);
    ZamperlaThunderboltCrossTieUserObj options;
    auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
    auto cross_tie_flags = thunderbolt_cross_tie_flags;
    segment_object->add_cross_ties(job_state, table, track,
                                   const_cast<Segment*>(segment), context, &cross_tie_flags, &options, piece_length, piece_start, piece_end,
                                   static_cast<double>(weight), 0.0);
    track->attach_lod_set(job_state, table, &lod_set.set());
}

ZamperlaThunderbolt1300TrackStyle::ZamperlaThunderbolt1300TrackStyle() : TrackStyle(TrackStyleId::zamperla_thunderbolt_1300, 1.3) {
    load_style_file(engine::FilePath("trackstyles/zamperla_thunderbolt_trackstyle.xml"));
    core.cross_tie_run_step =0.004;
    rail_points[0] = {.x = 0.65f, .y = 0.0f};
    rail_points[1] = {.x = 0.0f, .y = -0.56f};
    rail_points[2] = {.x = -0.65f, .y = 0.0f};
    core.reset_spine_types();
    auto* spine_type = core.set_spine_type(0, "3 Pipe");
    spine_type->kind = RailConnectorPlacementType::flanged_tube_connector;
    spine_type->weight = 1.1f;
    spine_type = core.set_spine_type(1, "2 Pipe");
    spine_type->kind = RailConnectorPlacementType::zamperla_two_tube_tie;
    spine_type->weight = 1.1f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::zamperla_two_tube_tie, 2.2f, 0.46, 0.0);
}
}
