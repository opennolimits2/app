#include "nolimits/special_track_parameters.hpp"

#include "engine/file_path.hpp"
#include "engine/scalar_math.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track_style.hpp"

namespace nolimits {
void SpecialTrackParameters::assign(SpecialTrackParameters const& source) {
    connection_offset = source.connection_offset;
    connection_length = source.connection_length;
    switch_one_sided_angle = source.switch_one_sided_angle;
    switch_one_sided_radius = source.switch_one_sided_radius;
    switch_two_sided_angle = source.switch_two_sided_angle;
    switch_two_sided_radius = source.switch_two_sided_radius;
    switch_width = source.switch_width;
    shift_distance = source.shift_distance;
    vert_rotation_center_offset_y = source.vert_rotation_center_offset_y;
    second_cross_tie_shear_factor = source.second_cross_tie_shear_factor;
    horz_dual_switch_object.assign(source.horz_dual_switch_object);
    vert_dual_switch_object.assign(source.vert_dual_switch_object);
    vert_single_left_switch_object.assign(source.vert_single_left_switch_object);
    vert_single_right_switch_object.assign(source.vert_single_right_switch_object);
    horz_single_left_switch_object.assign(source.horz_single_left_switch_object);
    horz_single_right_switch_object.assign(source.horz_single_right_switch_object);
    mirrored = source.mirrored;
    horz_dual_switch_object_inverted = source.horz_dual_switch_object_inverted;
    vert_switch_objects_inverted = source.vert_switch_objects_inverted;
    can_switch_track_shift_left_right = source.can_switch_track_shift_left_right;
    can_switch_track_shift_others = source.can_switch_track_shift_others;
    can_switch_track_rotate_left_right_horz = source.can_switch_track_rotate_left_right_horz;
    can_switch_track_rotate_left_right_vert = source.can_switch_track_rotate_left_right_vert;
    can_switch_track_rotate_others_vert = source.can_switch_track_rotate_others_vert;
    can_switch_track_rotate_others_horz = source.can_switch_track_rotate_others_horz;
    swing_switch_catwalk = source.swing_switch_catwalk;
    tilter_object.assign(source.tilter_object);
    tilter_x = source.tilter_x;
    tilter_y = source.tilter_y;
    tilter_width = source.tilter_width;
    swing_angle = source.swing_angle;
    fixed_swing_pivot = source.fixed_swing_pivot;
    fixed_swing_angle = source.fixed_swing_angle;
}

namespace {
enum class TilterVariant {
    four_meter_inverted,
    eight_meter_first,
    eight_meter_second,
    four_meter_second,
    four_meter_first,
};

TilterVariant tilter_variant(TrackStyleId style_id) {
    switch (style_id) {
    case TrackStyleId::vekoma_slc:
    case TrackStyleId::vekoma_sfc2:
    case TrackStyleId::vekoma_mk911:
    case TrackStyleId::vekoma_mk913:
    case TrackStyleId::band_m_inverted:
    case TrackStyleId::band_m_flyer:
    case TrackStyleId::intamin_impulse:
    case TrackStyleId::arrow_suspended:
    case TrackStyleId::gerstlauer_iic:
        return TilterVariant::four_meter_inverted;
    case TrackStyleId::band_m_dive:
    case TrackStyleId::band_m_wing:
        return TilterVariant::eight_meter_first;
    case TrackStyleId::arrow_4d:
        return TilterVariant::eight_meter_second;
    case TrackStyleId::vekoma_mk1101:
    case TrackStyleId::vekoma_mk1101_v2:
    case TrackStyleId::vekoma_mk1102:
        return TilterVariant::four_meter_second;
    default:
        return TilterVariant::four_meter_first;
    }
}
}

void SpecialTrackParameters::apply_tilter(TrackStyleId style_id) {
    switch (tilter_variant(style_id)) {
    case TilterVariant::four_meter_inverted: {
        engine::FilePath path("base:data/coaster/tilters/tilter4_4m_inv.lwo");
        tilter_object.assign_moved(path);
        tilter_x = 0.8;
        tilter_y = 0.6;
        return;
    }
    case TilterVariant::eight_meter_first: {
        engine::FilePath path("base:data/coaster/tilters/tilter8_4m.lwo");
        tilter_object.assign_moved(path);
        tilter_x = -1.2;
        tilter_y = 0.6;
        return;
    }
    case TilterVariant::eight_meter_second: {
        engine::FilePath path("base:data/coaster/tilters/tilter8_4m.lwo");
        tilter_object.assign_moved(path);
        tilter_x = -1.2;
        tilter_y = 0.8;
        return;
    }
    case TilterVariant::four_meter_second: {
        engine::FilePath path("base:data/coaster/tilters/tilter4_4m.lwo");
        tilter_object.assign_moved(path);
        tilter_x = -0.77;
        tilter_y = 0.62;
        tilter_width = 0.38;
        return;
    }
    case TilterVariant::four_meter_first: {
        engine::FilePath path("base:data/coaster/tilters/tilter4_4m.lwo");
        tilter_object.assign_moved(path);
        tilter_x = -0.8;
        tilter_y = 0.6;
        return;
    }
    }
}

void SpecialTrackParameters::reset() {
    connection_offset = 0.4;
    connection_length = 0.4;
    switch_one_sided_angle = engine::radians(40.0);
    switch_one_sided_radius = 6.5;
    switch_two_sided_angle = engine::radians(30.0);
    switch_two_sided_radius = 6.5;
    switch_width = 0;
    shift_distance = 1.8;
    vert_rotation_center_offset_y = -0.5;
    horz_dual_switch_object.clear();
    vert_dual_switch_object.clear();
    vert_single_left_switch_object.clear();
    vert_single_right_switch_object.clear();
    horz_single_left_switch_object.clear();
    horz_single_right_switch_object.clear();
    horz_dual_switch_object_inverted = false;
    vert_switch_objects_inverted = false;
    mirrored = false;
    second_cross_tie_shear_factor = 0.5;
    can_switch_track_shift_left_right = true;
    can_switch_track_shift_others = true;
    fixed_swing_pivot = false;
    fixed_swing_angle = false;
    swing_angle = 0;
    can_switch_track_rotate_left_right_horz = false;
    can_switch_track_rotate_left_right_vert = false;
    can_switch_track_rotate_others_vert = false;
    can_switch_track_rotate_others_horz = false;
    swing_switch_catwalk = false;
}
}
