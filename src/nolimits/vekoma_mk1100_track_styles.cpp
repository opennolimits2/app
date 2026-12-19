#include "nolimits/vekoma_mk1100_old_track_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/vekoma_mk1100_v2_track_style.hpp"

#include <array>

namespace nolimits {

namespace {

constexpr double VEKOMA_MK1100_TRACK_WIDTH = 1.1;
constexpr double VEKOMA_MK1100_V2_OPEN_END_MARGIN =0.005;

}

VekomaMK1100OldTrackStyle::VekomaMK1100OldTrackStyle(TrackStyleId track_style_id) : TrackStyle(track_style_id, VEKOMA_MK1100_TRACK_WIDTH) {
    auto offset = -0.3f;
    if (track_style_id == TrackStyleId::vekoma_mk1102) {
        load_style_file(engine::FilePath("trackstyles/vek_mk1102_trackstyle.xml"));
        offset = 0.3f;
    } else {
        load_style_file(engine::FilePath("trackstyles/vek_mk1100_trackstyle.xml"));
    }
    chain.antiroll_skip_left_when_tire = true;
    chain.antiroll_skip_right_when_tire = true;
    center_tube_height = offset;
    rail_points[0] = {.x = 0.55f, .y = 0.0f};
    rail_points[1] = {.x = 0.0f, .y = offset};
    rail_points[2] = {.x = -0.55f, .y = 0.0f};
    core.reset_spine_types();
    core.set_spine_type(0, "Standard")->weight = 1.1f;
}

VekomaMK1100V2TrackStyle::VekomaMK1100V2TrackStyle(TrackStyleId track_style_id) : TrackStyle(track_style_id, VEKOMA_MK1100_TRACK_WIDTH) {
    alternative = track_style_id == TrackStyleId::vekoma_mk1103;
    core.cross_tie_open_end_margin = VEKOMA_MK1100_V2_OPEN_END_MARGIN;
    core.spine_open_end_margin = VEKOMA_MK1100_V2_OPEN_END_MARGIN;
    load_style_file(engine::FilePath("base:data/coasterstyles/vek_mk1101_v2_track/vek_mk1100_trackstyle.xml"));
    rail_points[0] = {.x = 0.55f, .y = 0.0f};
    rail_points[1] = {.x = -0.55f, .y = 0.0f};
    rail_points[2] = {.x = 0.0f, .y = -0.3f};
    rail_points[3] = {.x = 0.0f, .y = -0.39f};
    rail_points[4] = {.x = 0.55f, .y = -0.58f};
    rail_points[5] = {.x = -0.55f, .y = -0.58f};
    core.reset_spine_types();
    auto* spine_type = core.set_spine_type(0, "Standard");
    spine_type->kind = RailConnectorPlacementType::pair_with_callback_a;
    spine_type->weight = 1.1f;
    spine_type = core.set_spine_type(1, "Thick");
    spine_type->kind = RailConnectorPlacementType::pair_with_callback_b;
    spine_type->weight = 1.1f;
    spine_type = core.set_spine_type(2, "C Box Beam");
    spine_type->kind = RailConnectorPlacementType::vekoma_mk1100_cbeam_connector;
    spine_type->weight = 1.1f;
    core.set_rasc_tie_intersection_length(RailConnectorPlacementType::vekoma_mk1100_cbeam_connector, 0.0, 0.0, 0.32);
}

}
