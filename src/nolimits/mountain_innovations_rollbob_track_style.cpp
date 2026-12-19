#include "nolimits/mountain_innovations_rollbob_track_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/section.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_styles.hpp"

#include <cmath>
#include <cstdint>

namespace nolimits {
engine::Vector2<float> const*MountainInnovationsRollbobTrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_up_to(this, index, 1);
}

engine::Vector3<double> MountainInnovationsRollbobTrackStyle::center_offset(Segment const*, std::int32_t) const {
    return constant_center_offset(-0.148);
}

std::int32_t MountainInnovationsRollbobTrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    return requested > 0 || segment->section->settings.type == SectionType::lift;
}

void MountainInnovationsRollbobTrackStyle::build_tie_step(TrackMeshContext const* context) const {
    if (context->at_piece_start || context->at_piece_end) {
        return;
    }
    auto const odd_step = (context->step_index & 1) != 0;
    ModelPlacementParameters const parameters;
    if (context->current_slot == 1) {
        auto const path = odd_step ? engine::FilePath("tie_berg2.lwo")
                                   : engine::FilePath("tie_berg1.lwo");
        place_model(context, &path, &parameters);
        return;
    }
    if (context->current_slot != 0) {
        return;
    }
    auto const path = odd_step ? engine::FilePath("tie_tal2.lwo")
                               : engine::FilePath("tie_tal1.lwo");
    place_model(context, &path, &parameters);
}

namespace {
constexpr double ROLLBOB_SPINE_SCALE = 0x1.4b9f559b3d07cp-2;
}

MountainInnovationsRollbobTrackStyle::MountainInnovationsRollbobTrackStyle() : TrackStyle(TrackStyleId::mountain_innovations_rollbob, 0.45) {
    load_style_file(engine::FilePath("base:data/coasterstyles/mi_rollbob/rollbob_trackstyle.xml"));
    auto const half_width = static_cast<float>(core.track_width * 0.5);
    rail_points[0] = {.x = -half_width, .y = 0.0f};
    rail_points[1] = {.x = half_width, .y = 0.0f};
    core.no_paint_metal = true;
    core.no_paint_name.text.assign("No Paint on Track");
    core.reset_spine_types();
    auto* spine_type = core.set_spine_type(0, "Talfahrt");
    spine_type->kind = RailConnectorPlacementType::rollbob_tie_valley;
    spine_type->scale = ROLLBOB_SPINE_SCALE;
    spine_type->weight = 0.8f;
    spine_type = core.set_spine_type(1, "Bergfahrt");
    spine_type->kind = RailConnectorPlacementType::rollbob_tie_mountain;
    spine_type->scale = ROLLBOB_SPINE_SCALE;
    spine_type->weight = 0.7f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::rollbob_tie_valley, 0x1.99999ap0, 0.0, 0.0);
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::rollbob_tie_mountain, 0x1.666666p0, 0.0, 0.0);
}

namespace {
constexpr float ROLLBOB_TUBE_OFFSET = 0.225f;

constexpr double ROLLBOB_STEP_FLOOR = 0.3;

constexpr double ROLLBOB_BEAM_SECOND_EXTENT = 0x1.560418bd70a3ep-3;

constexpr CrossTieFlag rollbob_cross_tie_flags = CrossTieFlag::ties_at_ends | CrossTieFlag::level_zero_color_map;
}

void MountainInnovationsRollbobTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                                  TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                                  double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto const settings_flag = context->settings().no_paint;
    auto const texture_flags = settings_flag ? TubeFlag::rollbob_rail_texture : TubeFlag{};
    auto const add_tube = [&](TubeFlag flags_value, float width) {
        auto flags = flags_value;
        lod_set.set().add_tube_lods(job_state, table, track, context, &flags, piece_length, piece_start, piece_end, 0.038f, width,
                                    0.0f, 0.0, 0.0);
    };
    add_tube(TubeFlag::rail | texture_flags, -ROLLBOB_TUBE_OFFSET);
    add_tube(TubeFlag::mirrored_rail | texture_flags, ROLLBOB_TUBE_OFFSET);
    auto const weight = spine_weight(segment);
    auto const add_cross_ties = [&] {
        auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
        auto cross_tie_flags = rollbob_cross_tie_flags;
        segment_object->add_cross_ties(job_state, table, track,
                                       const_cast<Segment*>(segment), context, &cross_tie_flags, nullptr, piece_length, piece_start,
                                       piece_end, static_cast<double>(weight), 0.0);
    };
    if (context->current_slot == 1) {
        add_cross_ties();
    } else if (context->current_slot == 0) {
        auto const step = piece_length * 1.5 / static_cast<double>(context->point_count);
        auto const piece_step = step > ROLLBOB_STEP_FLOOR ? std::fmin(step, 1.3) : ROLLBOB_STEP_FLOOR;
        auto const ring_estimate = 3.0 / piece_step;
        auto const ring_total = static_cast<std::int32_t>(ring_estimate + (!(ring_estimate >= 0.0) ? -0x1.ffffffffffffcp-2 : 0.5));
        auto const rings_per_repeat = ring_total > 1 ? ring_total : 1;
        auto const settings_value = static_cast<std::uint8_t>(settings_flag != 0 ? 3 : 2);
        auto const previous_connected = context->previous_slot != 0;
        auto const next_connected = context->next_slot != 0;
        auto const add_beams = [&](double second_extent) {
            BoxSpineSettings settings{.start_cap = previous_connected, .end_cap = next_connected, .kind = settings_value};
            auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
            segment_object->add_box_spines(job_state, table, track, rings_per_repeat, context, &settings, piece_length, piece_start, piece_end, piece_step,
                                           0.05, 0.008, second_extent, 0.0);
        };
        add_beams(-ROLLBOB_BEAM_SECOND_EXTENT);
        add_beams(ROLLBOB_BEAM_SECOND_EXTENT);
        add_cross_ties();
    }
    track->attach_lod_set(job_state, table, &lod_set.set());
}
}
