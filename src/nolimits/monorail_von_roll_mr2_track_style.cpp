#include "nolimits/monorail_von_roll_mr2_track_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/section.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_style_slot_helpers.hpp"

#include <cstdint>

namespace nolimits {
engine::Vector2<float> const*MonorailVonRollMR2TrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_up_to(this, index, 3);
}

void MonorailVonRollMR2TrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const {
    add_rail_lines(stack, slot, true);
}

engine::Vector3<double> MonorailVonRollMR2TrackStyle::center_offset(Segment const*, std::int32_t) const {
    return constant_center_offset(-0.2f);
}

void MonorailVonRollMR2TrackStyle::build_segment_meshes(engine::JobState*, PathTable*, Segment const*, TrackSegmentBuildContext*, double,
                                                          double, double, double) const {
}

void MonorailVonRollMR2TrackStyle::build_tie_step(TrackMeshContext const*) const {
}

MonorailVonRollMR2TrackStyle::MonorailVonRollMR2TrackStyle() : TrackStyle(TrackStyleId::monorail_von_roll_mr2, 0.55f) {
    load_style_file(engine::FilePath("monorail_large/trackstyle.xml"));
    auto const half_width = static_cast<float>(core.track_width * 0.5);
    rail_points[0] = {.x = -half_width, .y = 0.0f};
    rail_points[1] = {.x = -half_width, .y = -0.3f};
    rail_points[2] = {.x = half_width, .y = -0.3f};
    rail_points[3] = {.x = half_width, .y = 0.0f};
    core.reset_spine_types();
    auto* const spine_type = core.set_spine_type(0, "Standard");
    spine_type->weight = 2.0f;
    spine_type->weight_scales_with_segment = false;
}
}
