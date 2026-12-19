#include "nolimits/supports_place_prefab.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_prefab.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_template_or_prefab.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_style.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <string>

namespace nolimits {
namespace {
constexpr std::int32_t rail_connector_kind_twisted_180_degrees = 0x101;
constexpr std::int32_t rail_connector_kind_twisted_90_degrees = 0x102;
constexpr std::int32_t style_query_argument = 2;
constexpr std::int32_t FIRST_FOOTER_NODE_COUNT = 4;

constexpr std::int32_t rail_connector_kind_dive = 0x101;
constexpr std::int32_t rail_connector_kind_looping_box = 0;
constexpr std::int32_t rail_connector_kind_track_default = 2;
constexpr std::int32_t rail_connector_kind_corkscrew = 0x103;
constexpr std::array<double, 5> CORKSCREW_DISTANCES = {
    0.4064, 0.508, 0.762,
    0.9144, 1.0668,
};
constexpr float TRACK_DOUBLE_RISE_BASE = 0.7f;
constexpr double TRACK_DEFAULT_HEIGHT_FACTOR = 0.8;
constexpr engine::Vector3<double> TRACK_DEFAULT_DOWN = {.x = 0.0, .y = -1.0, .z = 0.0};
constexpr std::array<double, 5> TRACK_DEFAULT_DISTANCES = {
    0.4064, 0.508, 0x1.381d7dbf487fcp-1,
    0.762, 0.9144,
};
constexpr double LOOPING_BOX_MINIMUM_HEIGHT = 0.005;
constexpr std::int32_t rail_connector_kind_corkscrew_lift_hill = 0;
constexpr float LIFT_HILL_HALF_WIDTH = 1.5239999f;
constexpr float LIFT_HILL_CROSS_BEAM_SIZE = 0.254f;
constexpr float LIFT_HILL_CROSS_BEAM_EXTENSION = 0.127f;
constexpr float LIFT_HILL_LEG_BEAM_SIZE = 0.219075f;
constexpr float LIFT_HILL_LACING_SIZE = 0.0762f;
constexpr float LIFT_HILL_LACING_OFFSET = 0.0381f;
constexpr float LIFT_HILL_CLEARANCE = 0.3f;
constexpr float LIFT_HILL_SPACING = 6.35f;
constexpr std::int32_t rail_connector_kind_giga_box = 2;
constexpr std::uint32_t GIGA_BOX_PROPERTIES = 4;

bool giga_spine_kind(RailConnectorPlacementType kind) {
    switch (kind) {
    case RailConnectorPlacementType::int_900_two_tube:
    case RailConnectorPlacementType::int_900_three_tube_flanged:
    case RailConnectorPlacementType::int_900_four_tube_flanged:
    case RailConnectorPlacementType::zamperla_junior_two_pipe_support:
    case RailConnectorPlacementType::flanged_tube_connector:
    case RailConnectorPlacementType::four_tube_flanged_connector:
    case RailConnectorPlacementType::bts_spike_dragster_flanged_connector:
    case RailConnectorPlacementType::zierer_tc1200_two_tube:
    case RailConnectorPlacementType::zierer_tc1200_three_tube_connector:
    case RailConnectorPlacementType::zierer_fc700_two_tube:
    case RailConnectorPlacementType::zierer_esc900_two_tube:
    case RailConnectorPlacementType::zierer_tube_box_connector:
    case RailConnectorPlacementType::pair_with_callback_a:
    case RailConnectorPlacementType::pair_with_callback_b:
        return true;
    default:
        return false;
    }
}
constexpr std::array<double, 4> GIGA_STRAIGHT_DISTANCES = {
    0x1.381d7dbf487fcp-1, 0.762, 0x1.381d7dbf487fcp-2,
    0.4064,
};
constexpr double GIGA_DEFAULT_DISTANCE = 0.508;
constexpr double GIGA_WIDE_BEAM_SCALE = 1.1;
constexpr double GIGA_CORNER_TURN_BASE = 1.3;
constexpr float GIGA_GENTLE_BLEND_SCALE = 10.0f;
constexpr float GIGA_NEAR_OFFSET = 0.3f;
constexpr float GIGA_FAR_OFFSET = 0.7f;
constexpr float GIGA_BLEND_SCALE = 20.0f;
constexpr double GIGA_LINK_BEAM_SCALE = 0.99;
constexpr double GIGA_LINK_EXTENSION_SCALE = 0.01f;

enum class PrefabCase {
    unsupported,
    twisted_180_degrees,
    twisted_90_degrees,
    twisted_90_degrees_inwards,
    dive_arc_type_a,
    dive_double,
    looping_box,
    twisted_arc,
    twisted_single,
    twisted_double,
    dive_arc_type_b,
    four_d_single,
    four_d_180_degrees,
    four_d_90_degrees,
    four_d_structure_a,
    four_d_structure_b,
    suspended_single,
    suspended_double,
    suspended_90_degrees,
    inverted_catwalk_frame,
    rollbob_simple,
    track_default_single,
    track_default_double,
    track_default_double_90_degrees_a,
    track_default_double_90_degrees_b,
    corkscrew_single,
    corkscrew_lift_hill,
    giga_box_single,
    giga_box_double,
    giga_box_90_degrees_a,
    giga_box_90_degrees_b,
    giga_box_90_degrees_c,
};

PrefabCase prefab_case(std::string const& class_name) {
    if (class_name == "Twisted180Deg") {
        return PrefabCase::twisted_180_degrees;
    }
    if (class_name == "Twisted90Deg") {
        return PrefabCase::twisted_90_degrees;
    }
    if (class_name == "Twisted90DegInwards") {
        return PrefabCase::twisted_90_degrees_inwards;
    }
    if (class_name == "DiveArcTypeA") {
        return PrefabCase::dive_arc_type_a;
    }
    if (class_name == "DiveDouble") {
        return PrefabCase::dive_double;
    }
    if (class_name == "LoopingBox") {
        return PrefabCase::looping_box;
    }
    if (class_name == "DiveArcTypeB") {
        return PrefabCase::dive_arc_type_b;
    }
    if (class_name == "FourDSingle") {
        return PrefabCase::four_d_single;
    }
    if (class_name == "FourD180Deg") {
        return PrefabCase::four_d_180_degrees;
    }
    if (class_name == "FourD90Deg") {
        return PrefabCase::four_d_90_degrees;
    }
    if (class_name == "FourDStructureA") {
        return PrefabCase::four_d_structure_a;
    }
    if (class_name == "FourDStructureB") {
        return PrefabCase::four_d_structure_b;
    }
    if (class_name == "SuspendedSingle") {
        return PrefabCase::suspended_single;
    }
    if (class_name == "SuspendedDouble") {
        return PrefabCase::suspended_double;
    }
    if (class_name == "Suspended90Deg") {
        return PrefabCase::suspended_90_degrees;
    }
    if (class_name == "InvertedCatwalkFrame") {
        return PrefabCase::inverted_catwalk_frame;
    }
    if (class_name == "RollbobSimple") {
        return PrefabCase::rollbob_simple;
    }
    if (class_name == "TwistedArc") {
        return PrefabCase::twisted_arc;
    }
    if (class_name == "TwistedSingle") {
        return PrefabCase::twisted_single;
    }
    if (class_name == "TwistedDouble") {
        return PrefabCase::twisted_double;
    }
    if (class_name == "TrackDefaultSingle") {
        return PrefabCase::track_default_single;
    }
    if (class_name == "TrackDefaultDouble") {
        return PrefabCase::track_default_double;
    }
    if (class_name == "TrackDefaultDouble90DegA") {
        return PrefabCase::track_default_double_90_degrees_a;
    }
    if (class_name == "TrackDefaultDouble90DegB") {
        return PrefabCase::track_default_double_90_degrees_b;
    }
    if (class_name == "CorkscrewSingle") {
        return PrefabCase::corkscrew_single;
    }
    if (class_name == "CorkscrewLiftHillStruct") {
        return PrefabCase::corkscrew_lift_hill;
    }
    if (class_name == "GigaBoxSingle") {
        return PrefabCase::giga_box_single;
    }
    if (class_name == "GigaBoxDouble") {
        return PrefabCase::giga_box_double;
    }
    if (class_name == "GigaBox90DegTypeA") {
        return PrefabCase::giga_box_90_degrees_a;
    }
    if (class_name == "GigaBox90DegTypeB") {
        return PrefabCase::giga_box_90_degrees_b;
    }
    if (class_name == "GigaBox90DegTypeC") {
        return PrefabCase::giga_box_90_degrees_c;
    }
    return PrefabCase::unsupported;
}

}

void Placement::place_twisted_180_degrees() const {
    auto const variant_offset = static_cast<std::uint32_t>(first_variant - 1);
    auto const distance = variant_offset > 4 ? TWISTED_180_DEFAULT_DISTANCE : TWISTED_180_DISTANCES[variant_offset];
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto* const connector = add_connector(prefab_index, rail_connector_kind_twisted_180_degrees, size);
    if (connector->used_support_node_count < FIRST_FOOTER_NODE_COUNT) {
        return;
    }
    auto const flipped = rail_nodes_flipped();
    auto const first_index = flipped ? 2 : 1;
    auto const second_index = flipped ? 1 : 2;
    auto* const first_rail_node = connector->support_node(first_index, true);
    auto const start = node_position(first_rail_node);
    auto* const second_rail_node = connector->support_node(second_index, true);
    auto const end = node_position(second_rail_node);
    auto const heading = connector->connector_frame_heading();
    auto const delta = end - start;
    auto const half = delta * 0.5f;
    auto const center = start + half;
    auto const direction = engine::normalized(delta);
    auto const reach = static_cast<float>(distance * 0.5 + 2.0);
    auto const outer_distance = distance * 1.2000000476837158;
    auto const apex_offset = direction * reach;
    auto const apex = center + apex_offset;
    auto clearance = apex.y;
    if (terrain != nullptr) {
        engine::Vector3<float> query = {.x = apex.x, .y = 0, .z = apex.z};
        engine::Vector3<float> normal;
        terrain->height_and_normal_at(query, normal, false);
        clearance = apex.y - query.y;
    }
    auto const heading_float = static_cast<float>(heading);
    auto const outer = static_cast<float>(outer_distance);
    float ground_bonus = 0;
    if (clearance > 0.0f) {
        auto exponent = clearance * GENERATED_GROUND_DECAY;
        exponent = exponent / GENERATED_GROUND_SPAN;
        auto const decay = std::exp(exponent);
        auto const remaining = 1.0f - decay;
        ground_bonus = remaining * GENERATED_GROUND_SPAN + 0.0f;
    }
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto const extended = reach + outer;
    auto const tail_offset = direction * extended;
    auto const tail = center + tail_offset;
    auto* const free_node = supports->add_generated_free_node(prefab_index, &tail);
    auto* const first_footer = add_footer(prefab_index, apex, footer_type, heading_float, FOOTER_HEIGHT_OFFSET);
    auto const beyond_distance = extended + ground_bonus;
    auto const beyond_offset = direction * beyond_distance;
    auto const beyond = center + beyond_offset;
    auto* const second_footer = add_footer(prefab_index, beyond, footer_type, heading_float, FOOTER_HEIGHT_OFFSET);
    auto* const rail_node = connector->support_node(first_index, true);
    auto* const first_beam = add_beam(prefab_index, rail_node, free_node, size);
    auto* const second_beam = add_beam(prefab_index, free_node, second_footer, size);
    auto const ratio = reach / extended;
    auto* const split_node = supports->add_ungenerated_beam_node(prefab_index, first_beam, ratio);
    auto* const third_beam = add_beam(prefab_index, split_node, first_footer, size);
    supports->add_generated_beam_nodes(prefab_index, second_beam, false, false, BEAM_NODE_MARGIN, BEAM_NODE_TRAILING_MARGIN, BEAM_NODE_SPACING);
    supports->add_generated_beam_nodes(prefab_index, third_beam, false, false, BEAM_NODE_MARGIN, BEAM_NODE_TRAILING_MARGIN, BEAM_NODE_SPACING);
}

struct Placement::TwistedNinetyShape {
    bool inwards;
    float minimum_length;
    float ratio_numerator;
};

namespace {

constexpr Placement::TwistedNinetyShape TWISTED_90_DEGREES_SHAPE = {.inwards = false, .minimum_length = 3.0f, .ratio_numerator = 2.0f};
constexpr Placement::TwistedNinetyShape TWISTED_90_DEGREES_INWARDS_SHAPE = {.inwards = true, .minimum_length = 4.0f, .ratio_numerator = 3.0f};

}

void Placement::place_twisted_90_degrees(TwistedNinetyShape const& shape) const {
    auto const variant_offset = static_cast<std::uint32_t>(first_variant - 1);
    auto const size = variant_offset > 4 ? TWISTED_90_DEFAULT_SIZE : TWISTED_90_SIZES[variant_offset];
    auto const prefab_index = add_prefab_object();
    auto* const connector = add_connector(prefab_index, rail_connector_kind_twisted_90_degrees, size);
    if (connector->used_support_node_count < 1) {
        return;
    }
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto* const first_rail_node = connector->support_node(0, true);
    auto const anchor = node_position(first_rail_node);
    auto const heading = static_cast<float>(connector->connector_frame_heading());
    auto* const first_footer = add_footer(prefab_index, anchor, footer_type, heading, FOOTER_HEIGHT_OFFSET);
    auto* const beam = add_beam(prefab_index, first_rail_node, first_footer, size);
    auto const length = beam->length();
    supports->add_generated_beam_nodes(prefab_index, beam, false, false, 12.0f, 1.0f, 12.0f);
    if (!(length >= shape.minimum_length)) {
        return;
    }
    auto const ratio = shape.ratio_numerator / length;
    auto* const beam_node = supports->add_ungenerated_beam_node(prefab_index, beam, ratio);
    auto const axis_x = connector->placement.connector_frame.rows[0][0];
    auto const axis_z = connector->placement.connector_frame.rows[2][0];
    auto position = node_position(beam_node);
    auto const extension = height_above_terrain_blend(position, terrain, engine::radians(25.0f), 20.0f);
    if (!(extension >= 2.0f)) {
        return;
    }
    auto const shift_z = extension * static_cast<float>(axis_z);
    auto const shift_x = extension * static_cast<float>(axis_x);
    position.x = shape.inwards ? anchor.x - shift_x : shift_x + anchor.x;
    position.z = shape.inwards ? anchor.z - shift_z : shift_z + anchor.z;
    engine::Vector3<float> query = {.x = position.x, .y = 0, .z = position.z};
    engine::Vector3<float> normal;
    terrain->height_and_normal_at(query, normal, false);
    position.y = FOOTER_HEIGHT_OFFSET + query.y;
    auto* const second_footer = add_footer(prefab_index, position, footer_type, heading, FOOTER_HEIGHT_OFFSET);
    auto* const second_beam = add_beam(prefab_index, beam_node, second_footer, size);
    supports->add_generated_beam_nodes(prefab_index, second_beam, false, false, 4.0f, 1.0f, 12.0f);
}

void Placement::place_dive_arc_type_a() const {
    auto const variant_offset = static_cast<std::uint32_t>(first_variant - 1);
    auto const size = variant_offset > 3 ? TWISTED_90_DEFAULT_SIZE : DIVE_SIZES[variant_offset];
    auto const prefab_index = add_prefab_object();
    auto* const connector = add_connector(prefab_index, rail_connector_kind_dive, size);
    if (connector->used_support_node_count < FIRST_FOOTER_NODE_COUNT) {
        return;
    }
    auto* const first_rail_node = connector->support_node(1, true);
    auto const first = node_position(first_rail_node);
    auto* const second_rail_node = connector->support_node(2, true);
    auto const second = node_position(second_rail_node);
    auto const half = (second - first) * 0.5f;
    auto const center = first + half;
    auto const& connector_frame = connector->placement.connector_frame;
    auto const axis_x = static_cast<float>(connector_frame.rows[0][0]);
    auto const axis_z = static_cast<float>(connector_frame.rows[2][0]);
    auto const base_angle = std::atan2(axis_x, -axis_z);
    auto height = first.y;
    if (terrain != nullptr) {
        engine::Vector3<float> query = {.x = center.x, .y = 0, .z = center.z};
        engine::Vector3<float> normal;
        terrain->height_and_normal_at(query, normal, false);
        height = first.y - query.y;
    }
    auto const axis_y = static_cast<float>(connector_frame.rows[1][0]);
    auto const angle = base_angle + engine::radians(90.0f);
    float extension = 1.0f;
    if (height >= 0x1p-22f) {
        auto exponent = height * GENERATED_GROUND_DECAY;
        exponent = exponent / GENERATED_GROUND_SPAN;
        auto const decay = std::exp(exponent);
        auto const remaining = 1.0f - decay;
        extension = remaining * GENERATED_GROUND_SPAN + 1.0f;
    }
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    engine::Vector3<float> const axis = {.x = axis_x, .y = axis_y, .z = axis_z};
    auto const first_point = center - axis;
    auto const second_point = center + axis;
    auto const reach = axis * extension;
    auto const first_footer_point = center - reach;
    auto const second_footer_point = center + reach;
    auto* const first_free_node = supports->add_generated_free_node(prefab_index, &first_point);
    auto* const second_free_node = supports->add_generated_free_node(prefab_index, &second_point);
    auto* const first_footer = add_footer(prefab_index, first_footer_point, footer_type, angle, FOOTER_HEIGHT_OFFSET);
    auto* const second_footer = add_footer(prefab_index, second_footer_point, footer_type, angle, FOOTER_HEIGHT_OFFSET);
    add_beam(prefab_index, first_free_node, second_free_node, size);
    auto* const first_beam = add_beam(prefab_index, first_free_node, first_footer, size);
    auto* const second_beam = add_beam(prefab_index, second_free_node, second_footer, size);
    supports->add_generated_beam_nodes(prefab_index, first_beam, false, false, BEAM_NODE_MARGIN, BEAM_NODE_TRAILING_MARGIN, BEAM_NODE_SPACING);
    supports->add_generated_beam_nodes(prefab_index, second_beam, false, false, BEAM_NODE_MARGIN, BEAM_NODE_TRAILING_MARGIN, BEAM_NODE_SPACING);
}

void Placement::place_dive_double() const {
    auto const variant_offset = static_cast<std::uint32_t>(first_variant - 1);
    auto const size = variant_offset > 3 ? TWISTED_90_DEFAULT_SIZE : DIVE_SIZES[variant_offset];
    auto const prefab_index = add_prefab_object();
    auto* const connector = add_connector(prefab_index, rail_connector_kind_dive, size);
    if (connector->used_support_node_count < FIRST_FOOTER_NODE_COUNT) {
        return;
    }
    auto* const first_rail_node = connector->support_node(1, true);
    auto* const second_rail_node = connector->support_node(2, true);
    auto* const beam = add_beam(prefab_index, first_rail_node, second_rail_node, size);
    auto* const middle_node = supports->add_ungenerated_beam_node(prefab_index, beam, 0.5f);
    auto const middle = node_position(middle_node);
    auto const heading = static_cast<float>(connector->connector_frame_heading());
    auto const& connector_frame = connector->placement.connector_frame;
    auto axis_x = static_cast<float>(connector_frame.rows[0][0]);
    auto axis_y = static_cast<float>(connector_frame.rows[1][0]);
    auto axis_z = static_cast<float>(connector_frame.rows[2][0]);
    if (frame_yaw < 0.0) {
        axis_x = -axis_x;
        axis_y = -axis_y;
        axis_z = -axis_z;
    }
    auto height = middle.y;
    if (terrain != nullptr) {
        engine::Vector3<float> query = {.x = middle.x, .y = 0, .z = middle.z};
        engine::Vector3<float> normal;
        terrain->height_and_normal_at(query, normal, false);
        height = middle.y - query.y;
    }
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto const scale = static_cast<float>(static_cast<double>(height) * 0.4663076608430458);
    auto const shift_z = axis_z * scale;
    auto const shift_x = axis_x * scale;
    auto const shift_y = axis_y * scale;
    engine::Vector3<float> raised = {.x = middle.x + shift_x, .y = middle.y + shift_y, .z = middle.z + shift_z};
    auto* const first_footer = add_footer(prefab_index, middle, footer_type, heading, FOOTER_HEIGHT_OFFSET);
    auto* const second_beam = add_beam(prefab_index, middle_node, first_footer, size);
    auto const length = second_beam->length();
    supports->add_generated_beam_nodes(prefab_index, second_beam, false, false, 12.0f, 1.0f, 12.0f);
    if (!(length >= 3.0f)) {
        return;
    }
    auto const ratio = 2.0f / length;
    auto* const upper_node = supports->add_ungenerated_beam_node(prefab_index, second_beam, ratio);
    auto const ground = terrain->footer_ground_position(false, false, raised.x, raised.z, 1.0f, heading, FOOTER_HEIGHT_OFFSET);
    auto const first_sample = node_position(upper_node);
    auto const horizontal_x = first_sample.x - ground.x;
    auto const squared_x = horizontal_x * horizontal_x;
    auto const second_sample = node_position(upper_node);
    auto const horizontal_z = second_sample.z - ground.z;
    auto const squared_z = horizontal_z * horizontal_z;
    auto const horizontal = std::sqrt(squared_x + squared_z);
    auto const third_sample = node_position(upper_node);
    auto const vertical = third_sample.y - ground.y;
    auto const slope = std::atan2(horizontal, vertical);
    if (!(static_cast<double>(slope) <= 0.7679448710127046)) {
        return;
    }
    auto* const second_footer = add_footer(prefab_index, raised, footer_type, heading, FOOTER_HEIGHT_OFFSET);
    auto* const third_beam = add_beam(prefab_index, upper_node, second_footer, size);
    supports->add_generated_beam_nodes(prefab_index, third_beam, false, false, 4.0f, 1.0f, 12.0f);
}

void Placement::place_looping_box() const {
    auto const prefab_index = add_prefab_object();
    auto* const connector = add_connector(prefab_index, rail_connector_kind_looping_box, 0.0f);
    if (connector->used_support_node_count < 1) {
        return;
    }
    auto* const rail_node = connector->support_node(0, true);
    auto const position = node_position(rail_node);
    engine::Matrix4x3rm<float> float_frame;
    engine::convert<float>(*frame, float_frame);
    float_frame.rows[0][3] = position.x;
    float_frame.rows[1][3] = position.y;
    float_frame.rows[2][3] = position.z;
    auto const heading = static_cast<float>(connector->track_frame_heading(engine::radians(45.0)));
    engine::Vector3<float> query = {.x = position.x, .y = 0, .z = position.z};
    engine::Vector3<float> normal;
    terrain->height_and_normal_at(query, normal, false);
    auto const ground = query.y;
    auto const above_ground = position.y - ground;
    auto const clearance = above_ground - FOOTER_HEIGHT_OFFSET;
    auto const& rows = frame->rows;
    auto const horizontal_square = rows[0][2] * rows[0][2] + rows[2][2] * rows[2][2];
    auto const pitch = static_cast<double>(static_cast<float>(std::atan2(-rows[1][2], std::sqrt(horizontal_square))));
    float footer_x = 0;
    float footer_z = 0;
    if (pitch > engine::radians(45.0) || pitch < -engine::radians(45.0)) {
        engine::Vector3<float> const offset = {.x = 0, .y = clearance * 0.1f, .z = 0};
        engine::Vector3<float> rotated;
        engine::transform_point_matrix4x3rm_dispatched(float_frame, offset, rotated);
        footer_x = rotated.x;
        footer_z = rotated.z;
    } else {
        footer_x = float_frame.rows[0][3];
        footer_z = float_frame.rows[2][3];
    }
    engine::Vector3<float> const footer_position = {.x = footer_x, .y = ground, .z = footer_z};
    auto* const footer = add_footer(prefab_index, footer_position, FooterType::steel_box, heading, FOOTER_HEIGHT_OFFSET);
    if (static_cast<double>(clearance) < LOOPING_BOX_MINIMUM_HEIGHT) {
        return;
    }
    auto const flags = beam_flags | SupportFlag::absolute_roll;
    supports->add_generated_beam(prefab_index, rail_node, footer, BeamType::looping_box_beam, &flags, color, 0, 0, heading);
}

double Placement::track_default_distance() const {
    auto const variant_offset = static_cast<std::uint32_t>(first_variant - 1);
    double distance = TRACK_DEFAULT_DISTANCES[0];
    if (variant_offset <= 4) {
        distance = TRACK_DEFAULT_DISTANCES[variant_offset];
    } else if (segment != nullptr) {
        track_style->spine_kind_and_scale(segment, &distance);
    }
    return distance;
}

void Placement::place_track_default_single() const {
    auto const third_is_zero = third_variant == 0;
    auto const distance = track_default_distance();
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto* const connector = add_connector(prefab_index, rail_connector_kind_track_default, size);
    if (connector->used_support_node_count < 1) {
        return;
    }
    auto* const rail_node = connector->support_node(0, true);
    auto const position = node_position(rail_node);
    auto const heading = connector->connector_frame_heading();
    engine::Vector3<float> query = {.x = position.x, .y = 0, .z = position.z};
    engine::Vector3<float> normal;
    terrain->height_and_normal_at(query, normal, false);
    auto const lifted_ground = FOOTER_HEIGHT_OFFSET + query.y;
    auto const height = position.y - lifted_ground;
    auto const height_double = static_cast<double>(height);
    auto const scaled_distance = distance * TRACK_DEFAULT_HEIGHT_FACTOR;
    auto const keeps_option = height_double >= LOOPING_BOX_MINIMUM_HEIGHT && !(scaled_distance > height_double);
    auto const connection_style = keeps_option && third_is_zero ? FooterConnectionStyle::extended_a : FooterConnectionStyle::simple;
    auto const heading_float = static_cast<float>(heading);
    auto const rotated = connector->placement_track_frame()->rotate_vector(TRACK_DEFAULT_DOWN);
    auto const direction = engine::normalized(rotated);
    auto const direction_x = static_cast<float>(direction.x);
    auto const direction_y = static_cast<float>(direction.y);
    auto const direction_z = static_cast<float>(direction.z);
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto const lift = std::fmin(height * 0.5f, 0.4f);
    auto const lift_x = lift * direction_x;
    auto const lift_y = lift * direction_y;
    auto const lift_z = lift * direction_z;
    engine::Vector3<float> const footer_position = {.x = position.x + lift_x, .y = position.y + lift_y, .z = position.z + lift_z};
    auto const flags = beam_flags;
    auto* const footer = supports->add_generated_footer_node(prefab_index, &footer_position, footer_type, connection_style, color, &flags,
                                                             heading_float, FOOTER_HEIGHT_OFFSET);
    if (!(height_double >= LOOPING_BOX_MINIMUM_HEIGHT)) {
        return;
    }
    auto* const free_node = supports->add_generated_free_node(prefab_index, &footer_position);
    add_beam(prefab_index, rail_node, free_node, static_cast<float>(distance));
    add_beam(prefab_index, free_node, footer, static_cast<float>(distance));
}

struct Placement::TrackDoubleShape {
    bool turned;
    bool second_side;
};

namespace {

constexpr Placement::TrackDoubleShape TRACK_DOUBLE_STRAIGHT_SHAPE = {.turned = false, .second_side = false};
constexpr Placement::TrackDoubleShape TRACK_DOUBLE_TURNED_A_SHAPE = {.turned = true, .second_side = false};
constexpr Placement::TrackDoubleShape TRACK_DOUBLE_TURNED_B_SHAPE = {.turned = true, .second_side = true};

}

void Placement::place_track_default_double(TrackDoubleShape const& shape) const {
    auto const third_is_zero = third_variant == 0;
    auto const distance = track_default_distance();
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto* const connector = add_connector(prefab_index, rail_connector_kind_track_default, size);
    if (connector->used_support_node_count < 1) {
        return;
    }
    auto const turned = shape.turned;
    auto* const rail_node = connector->support_node(0, true);
    auto const position = node_position(rail_node);
    auto const& connector_frame = connector->placement.connector_frame;
    float angle = 0;
    float direction_x = 0;
    float direction_y = 0;
    float direction_z = 0;
    float pitch = 0;
    if (turned) {
        auto const axis_x = static_cast<float>(connector_frame.rows[0][1]);
        auto const axis_y = static_cast<float>(connector_frame.rows[1][1]);
        auto const axis_z = static_cast<float>(connector_frame.rows[2][1]);
        auto const first_angle = std::atan2(axis_x, -axis_z) + engine::radians(90.0f);
        auto const second_angle = static_cast<float>(static_cast<double>(first_angle) + engine::radians(-180.0));
        angle = shape.second_side ? second_angle : first_angle;
        auto const rotated = angle + engine::radians(90.0f);
        auto const sine = std::sin(rotated);
        auto const cosine = std::cos(rotated);
        direction_x = sine;
        direction_y = 0;
        direction_z = -cosine;
        auto const squared_x = axis_x * axis_x;
        auto const squared_z = axis_z * axis_z;
        auto const horizontal = std::sqrt(squared_x + squared_z);
        pitch = std::atan2(axis_y, horizontal);
    } else {
        angle = static_cast<float>(connector->connector_frame_heading());
        auto const axis_x = static_cast<float>(connector_frame.rows[0][0]);
        auto const axis_y = static_cast<float>(connector_frame.rows[1][0]);
        auto const axis_z = static_cast<float>(connector_frame.rows[2][0]);
        auto const mirrored = frame_yaw < 0.0;
        direction_x = mirrored ? -axis_x : axis_x;
        direction_y = mirrored ? -axis_y : axis_y;
        direction_z = mirrored ? -axis_z : axis_z;
    }
    auto const& track_frame = connector->placement.track_frame;
    engine::Vector3<double> const track_up = {.x = track_frame.rows[0][1], .y = track_frame.rows[1][1], .z = track_frame.rows[2][1]};
    auto const down = engine::normalized(engine::Vector3<double>{.x = -track_up.x, .y = -track_up.y, .z = -track_up.z});
    auto const down_x = static_cast<float>(down.x);
    auto const down_y = static_cast<float>(down.y);
    auto const down_z = static_cast<float>(down.z);
    auto const limited_pitch = std::fmin(pitch, engine::radians(60.0f));
    auto const clamped_pitch = pitch > -engine::radians(60.0f) ? limited_pitch : -engine::radians(60.0f);
    auto const lead_tangent = std::fabs(std::tan(clamped_pitch));
    auto const lead_factor = lead_tangent * 0.9f + 0.8f;
    auto const lead = static_cast<float>(distance * static_cast<double>(lead_factor));
    auto const lead_x = down_x * lead;
    auto const lead_y = down_y * lead;
    auto const lead_z = down_z * lead;
    engine::Vector3<float> const first_point = {.x = position.x + lead_x, .y = position.y + lead_y, .z = position.z + lead_z};
    engine::Vector3<float> query = {.x = first_point.x, .y = 0, .z = first_point.z};
    engine::Vector3<float> normal;
    terrain->height_and_normal_at(query, normal, false);
    auto const lifted_ground = FOOTER_HEIGHT_OFFSET + query.y;
    auto const remaining_height = first_point.y - lifted_ground;
    auto const clearance = static_cast<double>(remaining_height);
    auto const scaled_distance = distance * TRACK_DEFAULT_HEIGHT_FACTOR;
    auto const keeps_option = clearance >= LOOPING_BOX_MINIMUM_HEIGHT && !(scaled_distance > clearance);
    auto const connection_style = keeps_option && third_is_zero ? FooterConnectionStyle::extended_a : FooterConnectionStyle::simple;
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto const flags = beam_flags;
    auto* const first_footer = supports->add_generated_footer_node(prefab_index, &first_point, footer_type, connection_style, color, &flags,
                                                                   angle, FOOTER_HEIGHT_OFFSET);
    if (!(clearance >= LOOPING_BOX_MINIMUM_HEIGHT)) {
        return;
    }
    auto const beam_size = static_cast<float>(distance);
    auto* const first_free_node = supports->add_generated_free_node(prefab_index, &first_point);
    SupportBeam* last_beam = nullptr;
    if (turned) {
        auto const rise_pitch = pitch > 0.0f ? limited_pitch : 0.0f;
        auto const rise_tangent = std::fabs(std::tan(rise_pitch));
        auto const rise_factor = rise_tangent * TRACK_DOUBLE_RISE_BASE + TRACK_DOUBLE_RISE_BASE;
        auto const rise = static_cast<float>(distance * static_cast<double>(rise_factor));
        engine::Vector3<float> const second_point = {.x = first_point.x + 0.0f, .y = first_point.y + rise, .z = first_point.z + 0.0f};
        auto* const second_free_node = supports->add_generated_free_node(prefab_index, &second_point);
        add_beam(prefab_index, rail_node, first_free_node, beam_size);
        last_beam = add_beam(prefab_index, second_free_node, first_footer, beam_size);
    } else {
        add_beam(prefab_index, rail_node, first_free_node, beam_size);
        last_beam = add_beam(prefab_index, first_free_node, first_footer, beam_size);
    }
    if (!(remaining_height > 2.0f)) {
        return;
    }
    float ground_clearance = first_point.y;
    if (terrain != nullptr) {
        engine::Vector3<float> second_query = {.x = first_point.x, .y = 0, .z = first_point.z};
        engine::Vector3<float> second_normal;
        terrain->height_and_normal_at(second_query, second_normal, false);
        ground_clearance = first_point.y - second_query.y;
    }
    auto const drop = ground_clearance * 0.46630767f;
    auto const drop_z = direction_z * drop;
    auto const drop_x = direction_x * drop;
    auto const drop_y = direction_y * drop;
    engine::Vector3<float> const second_footer_point = {.x = first_point.x + drop_x, .y = first_point.y + drop_y, .z = drop_z + first_point.z};
    auto* const second_footer = supports->add_generated_footer_node(prefab_index, &second_footer_point, footer_type, connection_style, color,
                                                                    &flags, angle, FOOTER_HEIGHT_OFFSET);
    auto const start_position = node_position(last_beam->start_node);
    auto const start_offset = static_cast<double>(start_position.y - first_point.y);
    auto const long_factor = !turned || shape.second_side;
    auto const factor = long_factor ? 1.2000000476837158 : 0.5;
    auto const reach = distance * factor + start_offset;
    auto const beam_length = last_beam->length();
    float ratio = 0;
    if (beam_length >= 0x1p-22f) {
        ratio = static_cast<float>(reach) / beam_length;
    }
    auto const clamped_ratio = std::fmin(ratio, 1.0f);
    auto const split_ratio = ratio > 0.0f ? clamped_ratio : 0.0f;
    auto* const split_node = supports->add_ungenerated_beam_node(prefab_index, last_beam, split_ratio);
    auto* const final_beam = add_beam(prefab_index, split_node, second_footer, beam_size);
    auto const margin = static_cast<float>(distance * 3.0);
    supports->add_generated_beam_end_and_interior_nodes(prefab_index, final_beam, true, false, margin, margin, 12.0f);
}

void Placement::place_corkscrew_single() const {
    auto const variant_offset = static_cast<std::uint32_t>(first_variant - 1);
    auto const distance = variant_offset > 4 ? 0x1.381d7dbf487fcp-1 : CORKSCREW_DISTANCES[variant_offset];
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto* const connector = add_connector(prefab_index, rail_connector_kind_corkscrew, size);
    if (connector->used_support_node_count < 1) {
        return;
    }
    auto const third_is_zero = third_variant == 0;
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto* const rail_node = connector->support_node(0, true);
    auto const position = node_position(rail_node);
    auto const heading = static_cast<float>(connector->connector_frame_heading());
    engine::Vector3<float> query = {.x = position.x, .y = 0, .z = position.z};
    engine::Vector3<float> normal;
    terrain->height_and_normal_at(query, normal, false);
    auto const lifted_ground = FOOTER_HEIGHT_OFFSET + query.y;
    auto const clearance = static_cast<double>(position.y - lifted_ground);
    auto const scaled_distance = distance * TRACK_DEFAULT_HEIGHT_FACTOR;
    auto const keeps_option = clearance >= LOOPING_BOX_MINIMUM_HEIGHT && !(scaled_distance > clearance);
    auto const connection_style = keeps_option && third_is_zero ? FooterConnectionStyle::extended_a : FooterConnectionStyle::simple;
    auto const flags = beam_flags;
    auto* const footer = supports->add_generated_footer_node(prefab_index, &position, footer_type, connection_style, color, &flags, heading,
                                                             FOOTER_HEIGHT_OFFSET);
    if (!(clearance >= LOOPING_BOX_MINIMUM_HEIGHT)) {
        return;
    }
    add_beam(prefab_index, rail_node, footer, size);
}

void Placement::place_corkscrew_lift_hill() const {
    auto const prefab_index = add_prefab_object();
    auto* const connector = add_connector(prefab_index, rail_connector_kind_corkscrew_lift_hill, 0.0f);
    if (connector->used_support_node_count < 1) {
        return;
    }
    auto const footer_type = first_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto* const rail_node = connector->support_node(0, true);
    auto const position = node_position(rail_node);
    auto const lowering = static_cast<float>(std::fabs(std::sin(frame_yaw)) * 0.6f + 0.2f);
    auto const lowered = -0.254f - lowering;
    auto const center_x = position.x + 0.0f;
    auto const center_y = lowered + position.y;
    auto const center_z = position.z + 0.0f;
    auto const heading = static_cast<float>(connector->track_frame_heading(0x1.8da7e39bae2a3p0));
    auto const turned = heading + engine::radians(90.0f);
    auto const sine = std::sin(turned);
    auto const cosine = std::cos(turned);
    auto const offset_x = sine * LIFT_HILL_HALF_WIDTH;
    auto const offset_z = cosine * -LIFT_HILL_HALF_WIDTH;
    engine::Vector3<float> const first_point = {.x = center_x - offset_x, .y = center_y, .z = center_z - offset_z};
    engine::Vector3<float> const second_point = {.x = center_x + offset_x, .y = center_y + 0.0f, .z = center_z + offset_z};
    auto* const first_footer = add_footer(prefab_index, first_point, footer_type, heading, FOOTER_HEIGHT_OFFSET);
    auto* const second_footer = add_footer(prefab_index, second_point, footer_type, heading, FOOTER_HEIGHT_OFFSET);
    auto const first_footer_position = node_position(first_footer);
    auto const first_clearance = first_point.y - first_footer_position.y;
    auto const second_footer_position = node_position(second_footer);
    if (!(first_clearance > 0.0f)) {
        return;
    }
    auto const second_clearance = second_point.y - second_footer_position.y;
    if (!(second_clearance > 0.0f)) {
        return;
    }
    auto* const first_free_node = supports->add_generated_free_node(prefab_index, &first_point);
    auto* const second_free_node = supports->add_generated_free_node(prefab_index, &second_point);
    auto* const cross_beam = add_typed_beam(prefab_index, first_free_node, second_free_node, BeamType::i_beam, SupportFlag{},
                                            LIFT_HILL_CROSS_BEAM_SIZE, LIFT_HILL_CROSS_BEAM_SIZE, 0.0f);
    cross_beam->set_offsets(0.0f, 0.0f, LIFT_HILL_CROSS_BEAM_EXTENSION, LIFT_HILL_CROSS_BEAM_EXTENSION);
    cross_beam->start_extension = LIFT_HILL_CROSS_BEAM_EXTENSION;
    cross_beam->end_extension = LIFT_HILL_CROSS_BEAM_EXTENSION;
    auto* const first_leg = add_typed_beam(prefab_index, first_footer, first_free_node, BeamType::pipe, SupportFlag{},
                                           LIFT_HILL_LEG_BEAM_SIZE, 0.0f, 0.0f);
    auto* const second_leg = add_typed_beam(prefab_index, second_footer, second_free_node, BeamType::pipe, SupportFlag{},
                                            LIFT_HILL_LEG_BEAM_SIZE, 0.0f, 0.0f);
    auto* const middle_node = supports->add_ungenerated_beam_node(prefab_index, cross_beam, 0.5f);
    auto* const rail_beam = add_typed_beam(prefab_index, middle_node, rail_node, BeamType::pipe, SupportFlag{}, LIFT_HILL_LEG_BEAM_SIZE, 0.0f, 0.0f);
    rail_beam->start_extension = -0.127f;
    rail_beam->end_extension = 0.0f;
    auto const first_top = first_point.y;
    auto const first_height_sample = node_position(first_footer).y;
    auto const second_top = second_point.y;
    auto const second_height_sample = node_position(second_footer).y;
    auto const lower_top = second_top < first_top ? second_top : first_top;
    auto const first_sample = node_position(first_footer).y;
    auto const second_sample = node_position(second_footer).y;
    auto const upper_sample = first_sample < second_sample ? second_sample : first_sample;
    auto const lower_bound = lower_top + -LIFT_HILL_CLEARANCE;
    auto level = upper_sample + LIFT_HILL_CLEARANCE;
    auto const remainder = std::fmod(level, LIFT_HILL_SPACING);
    auto const advance = remainder > 0.0f ? LIFT_HILL_SPACING - remainder : remainder;
    level = level + advance;
    SupportNode* tail_first = first_footer;
    SupportNode* tail_second = second_footer;
    if (level < lower_bound) {
        auto const first_height = first_top - first_height_sample;
        auto const second_height = second_top - second_height_sample;
        auto const first_start_ratio = (upper_sample - node_position(first_footer).y) / first_height;
        auto const second_start_ratio = (upper_sample - node_position(second_footer).y) / second_height;
        auto* first_node = supports->add_ungenerated_beam_node(prefab_index, first_leg, first_start_ratio);
        auto* second_node = supports->add_ungenerated_beam_node(prefab_index, second_leg, second_start_ratio);
        do {
            auto* const previous_first_node = first_node;
            auto* const previous_second_node = second_node;
            auto const first_ratio = (level - node_position(first_footer).y) / first_height;
            auto const second_ratio = (level - node_position(second_footer).y) / second_height;
            first_node = supports->add_ungenerated_beam_node(prefab_index, first_leg, first_ratio);
            second_node = supports->add_ungenerated_beam_node(prefab_index, second_leg, second_ratio);
            add_typed_beam(prefab_index, first_node, second_node, BeamType::l_beam, SupportFlag{}, LIFT_HILL_LACING_SIZE,
                           LIFT_HILL_LACING_SIZE, 0.0f);
            auto* const first_diagonal = add_typed_beam(prefab_index, previous_first_node, second_node,
                                                        BeamType::l_beam, SupportFlag{}, LIFT_HILL_LACING_SIZE, LIFT_HILL_LACING_SIZE, 0.0f);
            first_diagonal->set_offsets(LIFT_HILL_LACING_OFFSET, 0.0f, 0.0f, 0.0f);
            auto* const second_diagonal = add_typed_beam(prefab_index, previous_second_node, first_node,
                                                         BeamType::l_beam, SupportFlag{}, LIFT_HILL_LACING_SIZE, LIFT_HILL_LACING_SIZE, 0.0f);
            second_diagonal->set_offsets(LIFT_HILL_LACING_OFFSET, 0.0f, 0.0f, 0.0f);
            level = level + LIFT_HILL_SPACING;
        } while (level < lower_bound);
        tail_first = first_node;
        tail_second = second_node;
    }
    auto* const first_tail = add_typed_beam(prefab_index, tail_first, second_free_node, BeamType::l_beam, SupportFlag{},
                                            LIFT_HILL_LACING_SIZE, LIFT_HILL_LACING_SIZE, 0.0f);
    first_tail->set_offsets(LIFT_HILL_LACING_OFFSET, 0.0f, 0.0f, 0.0f);
    auto* const second_tail = add_typed_beam(prefab_index, tail_second, first_free_node, BeamType::l_beam, SupportFlag{},
                                             LIFT_HILL_LACING_SIZE, LIFT_HILL_LACING_SIZE, 0.0f);
    second_tail->set_offsets(LIFT_HILL_LACING_OFFSET, 0.0f, 0.0f, 0.0f);
}

SpineProperties Placement::apply_spine_properties(SupportRailConnector* connector) const {
    double scale;
    auto const kind = track_style->spine_kind_and_scale(segment, &scale);
    if (!giga_spine_kind(kind)) {
        return {.kind = kind, .applied = false};
    }
    connector->set_properties(placement_value);
    return {.kind = kind, .applied = true};
}

namespace {

struct ConnectorColumn {
    float x;
    float y;
    float z;
};

ConnectorColumn connector_column(SupportRailConnector const& connector) {
    auto const& frame = connector.placement.connector_frame;
    return {.x = static_cast<float>(frame.rows[0][1]), .y = static_cast<float>(frame.rows[1][1]), .z = static_cast<float>(frame.rows[2][1])};
}

engine::Vector3<float> column_below(engine::Vector3<float> const& position, ConnectorColumn const& column, float distance) {
    auto const product_x = column.x * distance;
    auto const product_y = column.y * distance;
    auto const product_z = column.z * distance;
    return {.x = position.x - product_x, .y = position.y - product_y, .z = position.z - product_z};
}

}

double Placement::giga_straight_distance() const {
    auto const variant_offset = static_cast<std::uint32_t>(first_variant - 1);
    return variant_offset > 3 ? GIGA_DEFAULT_DISTANCE : GIGA_STRAIGHT_DISTANCES[variant_offset];
}

namespace {

void set_spine_extensions(SupportBeam* beam) {
    beam->start_extension = 0.1f;
    beam->end_extension = 0.0f;
}

}

SupportFlag Placement::giga_properties_flags() {
    return support_flags_from_properties(GIGA_BOX_PROPERTIES) | SupportFlag::absolute_roll;
}

void Placement::place_giga_box_single() const {
    auto const distance = giga_straight_distance();
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto* const connector = add_connector_with_properties(prefab_index, rail_connector_kind_giga_box, GIGA_BOX_PROPERTIES, size);
    if (connector->used_support_node_count < 1) {
        return;
    }
    auto* const rail_node = connector->support_node(0, true);
    auto const spine = apply_spine_properties(connector);
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto const heading = static_cast<float>(connector->connector_frame_heading());
    auto const position = node_position(rail_node);
    auto const column = connector_column(*connector);
    auto const near_point = column_below(position, column, GIGA_NEAR_OFFSET);
    auto const far_point = column_below(position, column, GIGA_FAR_OFFSET);
    auto const footer_point = spine.applied ? near_point : far_point;
    auto* const footer = add_footer(prefab_index, footer_point, footer_type, heading, FOOTER_HEIGHT_OFFSET);
    auto* const near_free_node = supports->add_generated_free_node(prefab_index, &near_point);
    auto const absolute_flags = beam_flags | SupportFlag::absolute_roll;
    SupportBeam* last_beam = nullptr;
    if (spine.applied) {
        add_beam_with_flags(prefab_index, rail_node, near_free_node, BeamType::box_beam, absolute_flags, size, size, heading);
        last_beam = add_beam_with_flags(prefab_index, near_free_node, footer, BeamType::box_beam, absolute_flags, size, size,
                                        heading);
    } else {
        auto* const far_free_node = supports->add_generated_free_node(prefab_index, &far_point);
        auto* const first_beam = add_beam_with_flags(prefab_index, rail_node, near_free_node, BeamType::box_beam,
                                                     giga_properties_flags(), size, size, heading);
        if (spine.kind == RailConnectorPlacementType::single_node) {
            set_spine_extensions(first_beam);
        }
        auto* const second_beam = add_beam_with_flags(prefab_index, near_free_node, far_free_node, BeamType::box_beam,
                                                      absolute_flags, size, size, heading);
        last_beam = add_beam_with_flags(prefab_index, far_free_node, footer, BeamType::box_beam, absolute_flags, size, size,
                                        heading);
        supports->add_generated_beam_node(prefab_index, first_beam, 1.0f);
        supports->add_generated_beam_node(prefab_index, second_beam, 0.0f);
    }
    auto const margin = static_cast<float>(distance * 5.0);
    supports->add_generated_beam_end_and_interior_nodes(prefab_index, last_beam, false, false, margin, margin, 12.0f);
}

namespace {

float giga_split_ratio(SupportBeam* beam, float size) {
    auto const first_length = beam->length();
    auto const second_length = beam->length();
    auto const third_length = beam->length();
    if (!(third_length >= 0x1p-22f)) {
        return 0.0f;
    }
    auto const base = size * 0.8f;
    auto const tenth = first_length * 0.1f;
    auto const bounded = base < tenth ? tenth : base;
    auto const limited = second_length < bounded ? second_length : bounded;
    return limited / beam->length();
}

}

void Placement::place_giga_box_double() const {
    auto const distance = giga_straight_distance();
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto* const connector = add_connector_with_properties(prefab_index, rail_connector_kind_giga_box, GIGA_BOX_PROPERTIES, size);
    if (connector->used_support_node_count < 1) {
        return;
    }
    auto* const rail_node = connector->support_node(0, true);
    auto const spine = apply_spine_properties(connector);
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto const position = node_position(rail_node);
    auto const column = connector_column(*connector);
    auto const near_point = column_below(position, column, GIGA_NEAR_OFFSET);
    auto const far_point = column_below(position, column, GIGA_FAR_OFFSET);
    auto const footer_point = spine.applied ? near_point : far_point;
    auto const heading = static_cast<float>(connector->connector_frame_heading());
    auto const turned = heading + engine::radians(90.0f);
    auto const sine = std::sin(turned);
    auto const cosine = std::cos(turned);
    auto const yaw_negative = frame_yaw < 0.0;
    auto const direction_z = yaw_negative ? cosine : -cosine;
    auto const blend = height_above_terrain_blend(footer_point, terrain, engine::radians(20.0f), GIGA_BLEND_SCALE);
    auto const shift_z = blend * direction_z;
    auto const direction_x = yaw_negative ? -sine : sine;
    auto const direction_y = yaw_negative ? -0.0f : 0.0f;
    auto const shift_x = direction_x * blend;
    auto const shift_y = direction_y * blend;
    engine::Vector3<float> const shifted_point = {.x = footer_point.x + shift_x, .y = footer_point.y + shift_y, .z = footer_point.z + shift_z};
    auto* const near_free_node = supports->add_generated_free_node(prefab_index, &near_point);
    auto* const footer = add_footer(prefab_index, footer_point, footer_type, heading, FOOTER_HEIGHT_OFFSET);
    auto* const shifted_footer = add_footer(prefab_index, shifted_point, footer_type, heading, FOOTER_HEIGHT_OFFSET);
    auto const absolute_flags = beam_flags | SupportFlag::absolute_roll;
    SupportBeam* link_beam = nullptr;
    if (spine.applied) {
        add_beam_with_flags(prefab_index, rail_node, near_free_node, BeamType::box_beam, absolute_flags, size, size, heading);
        link_beam = add_beam_with_flags(prefab_index, near_free_node, footer, BeamType::box_beam, absolute_flags, size, size,
                                        heading);
    } else {
        auto* const far_free_node = supports->add_generated_free_node(prefab_index, &far_point);
        auto* const first_beam = add_beam_with_flags(prefab_index, rail_node, near_free_node, BeamType::box_beam,
                                                     giga_properties_flags(), size, size, heading);
        if (spine.kind == RailConnectorPlacementType::single_node) {
            set_spine_extensions(first_beam);
        }
        auto* const second_beam = add_beam_with_flags(prefab_index, near_free_node, far_free_node, BeamType::box_beam,
                                                      absolute_flags, size, size, heading);
        supports->add_generated_beam_node(prefab_index, first_beam, 1.0f);
        supports->add_generated_beam_node(prefab_index, second_beam, 0.0f);
        link_beam = add_beam_with_flags(prefab_index, far_free_node, footer, BeamType::box_beam, absolute_flags, size, size,
                                        heading);
    }
    auto const ratio = giga_split_ratio(link_beam, size);
    auto* const split_node = supports->add_ungenerated_beam_node(prefab_index, link_beam, ratio);
    auto const width = static_cast<float>(distance * GIGA_LINK_BEAM_SCALE);
    auto* const shifted_beam = add_beam_with_flags(prefab_index, split_node, shifted_footer, BeamType::box_beam,
                                                   absolute_flags, width, width, heading);
    shifted_beam->start_extension = static_cast<float>(distance * GIGA_LINK_EXTENSION_SCALE);
    shifted_beam->end_extension = 0.0f;
    auto const margin = static_cast<float>(distance * 5.0);
    supports->add_generated_beam_end_and_interior_nodes(prefab_index, link_beam, false, false, margin, margin, 12.0f);
    supports->add_generated_beam_end_and_interior_nodes(prefab_index, shifted_beam, true, false, margin, margin, 12.0f);
}

double Placement::giga_corner_distance() const {
    auto const second = first_variant == 2 ? 0.762 : GIGA_DEFAULT_DISTANCE;
    return first_variant == 1 ? 0x1.381d7dbf487fcp-1 : second;
}

namespace {

struct CornerAngles {
    float angle;
    float sine;
    float cosine;
};

CornerAngles corner_angles(ConnectorColumn const& column) {
    auto const angle = std::atan2(column.x, -column.z) + engine::radians(90.0f);
    auto const turned = angle + engine::radians(90.0f);
    auto const sine = std::sin(turned);
    auto const cosine = std::cos(turned);
    return {.angle = angle, .sine = sine, .cosine = cosine};
}

}

void Placement::place_giga_box_90_degrees_a() const {
    auto const distance = giga_corner_distance();
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto* const connector = add_connector_with_properties(prefab_index, rail_connector_kind_giga_box, GIGA_BOX_PROPERTIES, size);
    if (connector->used_support_node_count < 1) {
        return;
    }
    auto* const rail_node = connector->support_node(0, true);
    auto const spine = apply_spine_properties(connector);
    auto const position = node_position(rail_node);
    auto const column = connector_column(*connector);
    auto const near_point = column_below(position, column, GIGA_NEAR_OFFSET);
    auto const turn = std::fabs(std::cos(std::fabs(frame_yaw) - QUARTER_TURN) * 0.5 + 0.5) * 0.5 + GIGA_CORNER_TURN_BASE;
    auto const reach = static_cast<float>(turn * distance) + GIGA_NEAR_OFFSET;
    auto const far_point = column_below(position, column, reach);
    auto const angles = corner_angles(column);
    auto* const far_free_node = supports->add_generated_free_node(prefab_index, &far_point);
    auto const absolute_flags = beam_flags | SupportFlag::absolute_roll;
    auto const wide = static_cast<float>(distance * GIGA_WIDE_BEAM_SCALE);
    SupportBeam* main_beam = nullptr;
    if (spine.applied) {
        main_beam = add_beam_with_flags(prefab_index, rail_node, far_free_node, BeamType::pipe, absolute_flags, wide, wide,
                                        angles.angle);
    } else {
        auto* const near_free_node = supports->add_generated_free_node(prefab_index, &near_point);
        auto* const first_beam = add_beam_with_flags(prefab_index, rail_node, near_free_node, BeamType::pipe,
                                                     giga_properties_flags(), wide, wide, angles.angle);
        main_beam = add_beam_with_flags(prefab_index, near_free_node, far_free_node, BeamType::pipe, absolute_flags, wide,
                                        wide, angles.angle);
        if (spine.kind == RailConnectorPlacementType::single_node) {
            set_spine_extensions(first_beam);
        }
        supports->add_generated_beam_node(prefab_index, first_beam, 1.0f);
        supports->add_generated_beam_node(prefab_index, main_beam, 0.0f);
    }
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto* const middle_node = supports->add_ungenerated_beam_node(prefab_index, main_beam, 0.5f);
    auto const middle = node_position(middle_node);
    auto const blend = height_above_terrain_blend(middle, terrain, engine::radians(20.0f), GIGA_BLEND_SCALE);
    auto const shift_z = angles.cosine * blend;
    auto const shift_x = angles.sine * blend;
    auto const shift_y = 0.0f * blend;
    engine::Vector3<float> const outer_point = {.x = middle.x - shift_x, .y = middle.y - shift_y, .z = shift_z + middle.z};
    auto* const middle_footer = add_footer(prefab_index, middle, footer_type, angles.angle, FOOTER_HEIGHT_OFFSET);
    auto* const outer_footer = add_footer(prefab_index, outer_point, footer_type, angles.angle, FOOTER_HEIGHT_OFFSET);
    auto* const middle_beam = add_beam_with_flags(prefab_index, middle_node, middle_footer, BeamType::box_beam, absolute_flags,
                                                  size, size, angles.angle);
    auto const ratio = giga_split_ratio(middle_beam, size);
    auto* const split_node = supports->add_ungenerated_beam_node(prefab_index, middle_beam, ratio);
    auto const width = static_cast<float>(distance * 0.97);
    auto* const outer_beam = add_beam_with_flags(prefab_index, split_node, outer_footer, BeamType::box_beam, absolute_flags,
                                                 width, width, angles.angle);
    outer_beam->start_extension = static_cast<float>(distance * GIGA_LINK_EXTENSION_SCALE);
    outer_beam->end_extension = 0.0f;
    auto const margin = static_cast<float>(distance * 4.0);
    supports->add_generated_beam_end_and_interior_nodes(prefab_index, middle_beam, false, false, margin, margin, 12.0f);
    supports->add_generated_beam_end_and_interior_nodes(prefab_index, outer_beam, true, false, margin, margin, 12.0f);
}

void Placement::place_giga_box_90_degrees_b() const {
    auto const distance = giga_corner_distance();
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto* const connector = add_connector_with_properties(prefab_index, rail_connector_kind_giga_box, GIGA_BOX_PROPERTIES, size);
    if (connector->used_support_node_count < 1) {
        return;
    }
    auto const spine = apply_spine_properties(connector);
    auto* const rail_node = connector->support_node(0, true);
    auto const position = node_position(rail_node);
    auto const column = connector_column(*connector);
    auto const near_point = column_below(position, column, GIGA_NEAR_OFFSET);
    auto const turn = std::fabs(std::cos(std::fabs(frame_yaw) - QUARTER_TURN) * 0.5 + 0.5) * 0.5 + GIGA_CORNER_TURN_BASE;
    auto const reach = static_cast<float>(turn * distance) + GIGA_NEAR_OFFSET;
    auto const far_point = column_below(position, column, reach);
    auto const angles = corner_angles(column);
    auto* const far_free_node = supports->add_generated_free_node(prefab_index, &far_point);
    auto const absolute_flags = beam_flags | SupportFlag::absolute_roll;
    auto const wide = static_cast<float>(distance * GIGA_WIDE_BEAM_SCALE);
    SupportBeam* main_beam = nullptr;
    if (spine.applied) {
        main_beam = add_beam_with_flags(prefab_index, rail_node, far_free_node, BeamType::pipe, absolute_flags, wide, wide,
                                        angles.angle);
    } else {
        auto* const near_free_node = supports->add_generated_free_node(prefab_index, &near_point);
        auto* const first_beam = add_beam_with_flags(prefab_index, rail_node, near_free_node, BeamType::pipe,
                                                     giga_properties_flags(), wide, wide, angles.angle);
        main_beam = add_beam_with_flags(prefab_index, near_free_node, far_free_node, BeamType::pipe, absolute_flags, wide,
                                        wide, angles.angle);
        if (spine.kind == RailConnectorPlacementType::single_node) {
            set_spine_extensions(first_beam);
        }
        supports->add_generated_beam_node(prefab_index, first_beam, 1.0f);
        supports->add_generated_beam_node(prefab_index, main_beam, 0.0f);
    }
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto* const high_node = supports->add_ungenerated_beam_node(prefab_index, main_beam, 0.55f);
    auto* const low_node = supports->add_ungenerated_beam_node(prefab_index, main_beam, 0.45f);
    auto const high = node_position(high_node);
    auto const low = node_position(low_node);
    auto const high_blend = height_above_terrain_blend(high, terrain, engine::radians(15.0f), GIGA_GENTLE_BLEND_SCALE);
    auto const high_shift_z = angles.cosine * high_blend;
    auto const high_shift_x = angles.sine * high_blend;
    auto const high_shift_y = 0.0f * high_blend;
    engine::Vector3<float> const high_outer = {.x = high.x + high_shift_x, .y = high.y + high_shift_y, .z = high.z - high_shift_z};
    auto const low_blend = height_above_terrain_blend(low, terrain, engine::radians(15.0f), GIGA_GENTLE_BLEND_SCALE);
    auto const low_shift_z = angles.cosine * low_blend;
    auto const low_shift_x = angles.sine * low_blend;
    auto const low_shift_y = 0.0f * low_blend;
    engine::Vector3<float> const low_outer = {.x = low.x - low_shift_x, .y = low.y - low_shift_y, .z = low.z + low_shift_z};
    auto* const high_footer = add_footer(prefab_index, high_outer, footer_type, angles.angle, FOOTER_HEIGHT_OFFSET);
    auto* const low_footer = add_footer(prefab_index, low_outer, footer_type, angles.angle, FOOTER_HEIGHT_OFFSET);
    auto* const high_beam = add_beam_with_flags(prefab_index, high_node, high_footer, BeamType::box_beam, absolute_flags, size,
                                                size, angles.angle);
    auto* const low_beam = add_beam_with_flags(prefab_index, low_node, low_footer, BeamType::box_beam, absolute_flags, size,
                                               size, angles.angle);
    auto const near_margin = static_cast<float>(distance * 3.0);
    auto const far_margin = static_cast<float>(distance * 5.0);
    supports->add_generated_beam_end_and_interior_nodes(prefab_index, high_beam, false, false, near_margin, far_margin, 12.0f);
    supports->add_generated_beam_end_and_interior_nodes(prefab_index, low_beam, true, false, near_margin, far_margin, 12.0f);
}

void Placement::place_giga_box_90_degrees_c() const {
    auto const distance = giga_corner_distance();
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto* const connector = add_connector_with_properties(prefab_index, rail_connector_kind_giga_box, GIGA_BOX_PROPERTIES, size);
    if (connector->used_support_node_count < 1) {
        return;
    }
    auto const spine = apply_spine_properties(connector);
    auto* const rail_node = connector->support_node(0, true);
    auto const position = node_position(rail_node);
    auto const column = connector_column(*connector);
    auto const near_point = column_below(position, column, GIGA_NEAR_OFFSET);
    auto const long_distance = distance * 1.5;
    auto const turn = std::fabs(std::cos(std::fabs(frame_yaw) - QUARTER_TURN) * 0.5 + 0.5) * 0.6 +
                      1.4;
    auto const reach = static_cast<float>(turn * long_distance) + GIGA_NEAR_OFFSET;
    auto const far_point = column_below(position, column, reach);
    auto const angles = corner_angles(column);
    auto* const far_free_node = supports->add_generated_free_node(prefab_index, &far_point);
    auto const absolute_flags = beam_flags | SupportFlag::absolute_roll;
    auto const narrow = static_cast<float>(distance * 0.9);
    SupportBeam* main_beam = nullptr;
    if (spine.applied) {
        main_beam = add_beam_with_flags(prefab_index, rail_node, far_free_node, BeamType::pipe, absolute_flags, narrow,
                                        narrow, angles.angle);
    } else {
        auto* const near_free_node = supports->add_generated_free_node(prefab_index, &near_point);
        auto* const first_beam = add_beam_with_flags(prefab_index, rail_node, near_free_node, BeamType::pipe,
                                                     giga_properties_flags(), narrow, narrow, angles.angle);
        main_beam = add_beam_with_flags(prefab_index, near_free_node, far_free_node, BeamType::pipe, absolute_flags,
                                        narrow, narrow, angles.angle);
        if (spine.kind == RailConnectorPlacementType::single_node) {
            set_spine_extensions(first_beam);
        }
        supports->add_generated_beam_node(prefab_index, first_beam, 1.0f);
        supports->add_generated_beam_node(prefab_index, main_beam, 0.0f);
    }
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto* const first_node = supports->add_ungenerated_beam_node(prefab_index, main_beam, 0.27f);
    auto* const second_node = supports->add_ungenerated_beam_node(prefab_index, main_beam, 0.5f);
    auto const first = node_position(first_node);
    auto const second = node_position(second_node);
    auto const blend = height_above_terrain_blend(second, terrain, engine::radians(40.0f), GIGA_BLEND_SCALE);
    auto const shift_z = angles.cosine * blend;
    auto const shift_x = angles.sine * blend;
    auto const shift_y = 0.0f * blend;
    engine::Vector3<float> const outer_point = {.x = second.x + shift_x, .y = second.y + shift_y, .z = second.z - shift_z};
    auto* const first_footer = add_footer(prefab_index, first, footer_type, angles.angle, FOOTER_HEIGHT_OFFSET);
    auto* const outer_footer = add_footer(prefab_index, outer_point, footer_type, angles.angle, FOOTER_HEIGHT_OFFSET);
    auto* const first_beam = add_beam_with_flags(prefab_index, first_node, first_footer, BeamType::box_beam, absolute_flags,
                                                 size, size, angles.angle);
    static_cast<void>(first_beam->length());
    static_cast<void>(first_beam->length());
    auto const width = static_cast<float>(distance * GIGA_LINK_BEAM_SCALE);
    auto* const outer_beam = add_beam_with_flags(prefab_index, second_node, outer_footer, BeamType::box_beam, absolute_flags,
                                                 width, width, angles.angle);
    auto const margin = static_cast<float>(distance * 5.0);
    supports->add_generated_beam_end_and_interior_nodes(prefab_index, first_beam, false, false, margin, margin, 12.0f);
    supports->add_generated_beam_end_and_interior_nodes(prefab_index, outer_beam, true, false, margin, margin, 12.0f);
}

void Supports::place_rail_connector_prefab(SupportPrefab const* prefab, engine::Matrix4x3rm<double> const* frame, CustomTrack* track,
                                             double const* step_coord, Terrain* terrain, std::uint8_t placement_value, std::uint32_t color,
                                             SupportTrackPoint* point, bool dims_tunnel) {
    auto const placement_case = prefab_case(prefab->class_name);
    if (placement_case == PrefabCase::unsupported) {
        return;
    }
    auto* const owner = coaster;
    if (owner == nullptr) {
        return;
    }
    auto* const style = owner->style.get();
    if (style == nullptr) {
        return;
    }
    auto* const track_style = style->track_style.get();
    if (track_style == nullptr) {
        return;
    }
    auto* const segment = track->segmentation.segment_at(StepCoord{*step_coord});
    std::int32_t style_query = 0;
    if (segment != nullptr) {
        style_query = track_style->has_feature(style_query_argument, segment);
    }
    auto const beam_flags = with_flag(support_flags_from_properties(placement_value), SupportFlag::dims_tunnel, dims_tunnel);
    auto* const connector = point->rail_connector.get();
    auto const first_variant = prefab->variant_index(*connector, 0);
    auto const second_variant = prefab->variant_index(*connector, 1);
    auto const third_variant = prefab->variant_index(*connector, 2);
    auto const frame_yaw = std::atan2(frame->rows[1][0], frame->rows[1][1]);
    Placement const placement = {
        .supports = this,
        .prefab = prefab,
        .frame = frame,
        .track = track,
        .track_style = track_style,
        .segment = segment,
        .step_coord = step_coord,
        .terrain = terrain,
        .placement_value = placement_value,
        .color = color,
        .point = point,
        .dims_tunnel = dims_tunnel,
        .inverted = track_style->core.inverted,
        .style_query = style_query != 0,
        .beam_flags = beam_flags,
        .first_variant = first_variant,
        .second_variant = second_variant,
        .third_variant = third_variant,
        .frame_yaw = frame_yaw,
    };
    switch (placement_case) {
    case PrefabCase::twisted_180_degrees:
        placement.place_twisted_180_degrees();
        return;
    case PrefabCase::twisted_90_degrees:
        placement.place_twisted_90_degrees(TWISTED_90_DEGREES_SHAPE);
        return;
    case PrefabCase::twisted_90_degrees_inwards:
        placement.place_twisted_90_degrees(TWISTED_90_DEGREES_INWARDS_SHAPE);
        return;
    case PrefabCase::dive_arc_type_a:
        placement.place_dive_arc_type_a();
        return;
    case PrefabCase::dive_double:
        placement.place_dive_double();
        return;
    case PrefabCase::looping_box:
        placement.place_looping_box();
        return;
    case PrefabCase::dive_arc_type_b:
        placement.place_dive_arc_type_b();
        return;
    case PrefabCase::four_d_single:
        placement.place_four_d_single();
        return;
    case PrefabCase::four_d_180_degrees:
        placement.place_four_d_180_degrees();
        return;
    case PrefabCase::four_d_90_degrees:
        placement.place_four_d_90_degrees();
        return;
    case PrefabCase::four_d_structure_a:
        placement.place_four_d_structure_a();
        return;
    case PrefabCase::four_d_structure_b:
        placement.place_four_d_structure_b();
        return;
    case PrefabCase::suspended_single:
        placement.place_suspended_single();
        return;
    case PrefabCase::suspended_double:
        placement.place_suspended_double();
        return;
    case PrefabCase::suspended_90_degrees:
        placement.place_suspended_90_degrees();
        return;
    case PrefabCase::inverted_catwalk_frame:
        placement.place_inverted_catwalk_frame();
        return;
    case PrefabCase::rollbob_simple:
        placement.place_rollbob_simple();
        return;
    case PrefabCase::twisted_arc:
        placement.place_twisted_arc();
        return;
    case PrefabCase::twisted_single:
        placement.place_twisted_single();
        return;
    case PrefabCase::twisted_double:
        placement.place_twisted_double();
        return;
    case PrefabCase::track_default_single:
        placement.place_track_default_single();
        return;
    case PrefabCase::track_default_double:
        placement.place_track_default_double(TRACK_DOUBLE_STRAIGHT_SHAPE);
        return;
    case PrefabCase::track_default_double_90_degrees_a:
        placement.place_track_default_double(TRACK_DOUBLE_TURNED_A_SHAPE);
        return;
    case PrefabCase::track_default_double_90_degrees_b:
        placement.place_track_default_double(TRACK_DOUBLE_TURNED_B_SHAPE);
        return;
    case PrefabCase::corkscrew_single:
        placement.place_corkscrew_single();
        return;
    case PrefabCase::corkscrew_lift_hill:
        placement.place_corkscrew_lift_hill();
        return;
    case PrefabCase::giga_box_single:
        placement.place_giga_box_single();
        return;
    case PrefabCase::giga_box_double:
        placement.place_giga_box_double();
        return;
    case PrefabCase::giga_box_90_degrees_a:
        placement.place_giga_box_90_degrees_a();
        return;
    case PrefabCase::giga_box_90_degrees_b:
        placement.place_giga_box_90_degrees_b();
        return;
    case PrefabCase::giga_box_90_degrees_c:
        placement.place_giga_box_90_degrees_c();
        return;
    case PrefabCase::unsupported:
        return;
    }
}

namespace {
constexpr std::int32_t rail_connector_kind_arc = 0x101;

constexpr std::int32_t rail_connector_kind_twisted_single = 0x100;

constexpr std::array<double, 4> DIVE_ARC_TYPE_B_DISTANCES = {
    0.508, 0x1.381d7dbf487fcp-1, 0.9144,
    1.0668,
};

constexpr std::array<float, 3> TWISTED_SINGLE_SIZES = {0.4064f, 0.508f,
                                                       0.762f};

constexpr std::int32_t rail_connector_kind_four_d = 0x104;

constexpr std::int32_t rail_connector_kind_four_d_styled = 0x107;

constexpr std::array<float, 3> FOUR_D_SINGLE_SIZES = {0.508f, 0.6096f,
                                                      0.9144f};

constexpr double THREE_FEET = 0.9144;

constexpr double THREE_AND_A_HALF_FEET = 1.0668;

constexpr float FOUR_D_BRACE_SIZE = 0.6096f;

constexpr double FOUR_D_REACH_OFFSET = 4.2f;

constexpr double FOUR_D_HEIGHT_OFFSET = 0.2f;

constexpr double FOUR_FEET = 0x1.381d7dbf487fcp0;

constexpr double FOUR_D_CROSS_BRACE_MARGIN = -0x1.381d7dbf487fcp-3;

constexpr float FOUR_D_BLEND_SCALE = 20.0f;

constexpr float FOUR_D_CROSS_BRACE_ROLL = -0.3f;

constexpr std::int32_t rail_connector_kind_four_d_ninety = 0x105;

constexpr std::int32_t rail_connector_kind_four_d_structure_a = 0x106;

constexpr std::int32_t rail_connector_kind_suspended = 0x108;

constexpr std::int32_t rail_connector_kind_suspended_ninety = 0x109;

constexpr auto suspended_beam_flags = SupportFlag::open_start_cap | SupportFlag::open_end_cap;

constexpr double SUSPENDED_REACH_OFFSET = 2.25;

constexpr float SUSPENDED_COLUMN_WIDTH = 0.4064f;

constexpr float SUSPENDED_COLUMN_HEIGHT = 0.6096f;

constexpr float SUSPENDED_HANGER_RAISE = 0.3048f;

constexpr float SUSPENDED_ARM_WIDTH = 0.38608f;

constexpr float SUSPENDED_ARM_EXTENSION = -0.01f;

constexpr std::array<double, 4> SUSPENDED_DOUBLE_DISTANCES = {
    1.0668, 0x1.381d7dbf487fcp0, 0.762,
    0x1.381d7dbf487fcp-1,
};

constexpr double FOUR_D_NINETY_REACH_BASE = 1.5;

constexpr double FOUR_D_NINETY_CROSS_BRACE_MINIMUM = 0.2032;

constexpr std::int32_t rail_connector_kind_catwalk = 0;

constexpr std::int32_t rail_connector_kind_rollbob = 2;

constexpr float CATWALK_BEAM_SIZE = 0.1524f;

struct CatwalkShape {
    float height;
    float drop;
    double span;
};

constexpr CatwalkShape CATWALK_DEFAULT_SHAPE = {.height = 0.5f, .drop = 3.2f, .span = 4.7f};

constexpr CatwalkShape CATWALK_NARROW_SHAPE = {.height = 0.8f,
                                               .drop = 3.3f,
                                               .span = 4.4f};

constexpr CatwalkShape CATWALK_MEDIUM_SHAPE = {.height = 0.5f, .drop = 3.5f, .span = 4.7f};

constexpr CatwalkShape CATWALK_WIDE_SHAPE = {.height = 0.9f,
                                             .drop = 4.1f,
                                             .span = 3.8f};

constexpr CatwalkShape CATWALK_SLIM_SHAPE = {.height = 0.32f,
                                             .drop = 3.15f,
                                             .span = 3.7f};

constexpr CatwalkShape CATWALK_LONG_SHAPE = {.height = 0.5f, .drop = 3.5f, .span = 5.8f};

CatwalkShape catwalk_shape(CoasterStyleId style_id) {
    switch (style_id) {
    case CoasterStyleId::vekoma_slc:
    case CoasterStyleId::vekoma_face2_face:
        return CATWALK_NARROW_SHAPE;
    case CoasterStyleId::band_m_inverted:
        return CATWALK_MEDIUM_SHAPE;
    case CoasterStyleId::intamin_impulse:
        return CATWALK_WIDE_SHAPE;
    case CoasterStyleId::arrow_suspended:
        return CATWALK_SLIM_SHAPE;
    case CoasterStyleId::band_m_flyer:
        return CATWALK_LONG_SHAPE;
    default:
        return CATWALK_DEFAULT_SHAPE;
    }
}
}

double Placement::suspended_distance() const {
    auto distance = THREE_FEET;
    if (first_variant == 2) {
        distance = FOUR_FEET;
    }
    if (first_variant == 1) {
        distance = THREE_AND_A_HALF_FEET;
    }
    return distance;
}

double Placement::four_d_distance() const {
    auto distance = TWISTED_180_DEFAULT_DISTANCE;
    if (first_variant == 2) {
        distance = THREE_AND_A_HALF_FEET;
    }
    if (first_variant == 1) {
        distance = THREE_FEET;
    }
    return distance;
}

SupportBeam* Placement::add_sized_beam(std::int32_t prefab_index, SupportNode* start, SupportNode* end, BeamType type,
                                         SupportFlag flags, float width, float height, float roll) const {
    return supports->add_generated_beam(prefab_index, start, end, type, &flags, color, width, height, roll);
}

std::int32_t Placement::add_structure_braces(SupportRailConnector* connector, std::int32_t prefab_index, SupportFlag braced_flags) const {
    auto const count = connector->used_support_node_count;
    if (count == 6) {
        auto* const first_rail_node = connector->support_node(2, true);
        auto* const second_rail_node = connector->support_node(3, true);
        add_sized_beam(prefab_index, first_rail_node, second_rail_node, BeamType::pipe, braced_flags, FOUR_D_BRACE_SIZE,
                       FOUR_D_BRACE_SIZE, 0);
        auto* const third_rail_node = connector->support_node(4, true);
        auto* const fourth_rail_node = connector->support_node(5, true);
        add_sized_beam(prefab_index, third_rail_node, fourth_rail_node, BeamType::pipe, braced_flags, FOUR_D_BRACE_SIZE,
                       FOUR_D_BRACE_SIZE, 0);
        return connector->used_support_node_count;
    }
    if (count < 4) {
        return count;
    }
    auto* const first_rail_node = connector->support_node(2, true);
    auto* const second_rail_node = connector->support_node(3, true);
    add_sized_beam(prefab_index, first_rail_node, second_rail_node, BeamType::pipe, braced_flags, FOUR_D_BRACE_SIZE,
                   FOUR_D_BRACE_SIZE, 0);
    return connector->used_support_node_count;
}

std::int32_t Placement::add_prefab_object() const {
    auto const index = supports->add_generated_object(prefab->type,static_cast<engine::RefObject*>(point));
    return static_cast<std::int32_t>(index);
}

SupportRailConnector* Placement::add_connector(std::int32_t prefab_index, std::int32_t kind, float size) const {
    return add_connector_with_properties(prefab_index, kind, placement_value, size);
}

SupportRailConnector* Placement::add_connector_with_properties(std::int32_t prefab_index, std::int32_t kind, std::uint32_t properties,
                                                                 float size) const {
    return supports->add_rail_connector(prefab_index, kind, properties, color, size, frame, track, step_coord, dims_tunnel);
}

engine::Vector3<float> Placement::node_position(SupportNode* node) const {
    SupportBeamFrames frames;
    return node->position(&frames);
}

bool Placement::rail_nodes_flipped() const {
    auto const negative = !(frame_yaw >= 0.0);
    auto const non_negative = frame_yaw >= 0.0;
    auto const below_quarter = !(std::fabs(frame_yaw) >= QUARTER_TURN);
    auto const condition = below_quarter ? negative : non_negative;
    return inverted != condition;
}

SupportFooterNode* Placement::add_footer(std::int32_t prefab_index, engine::Vector3<float> const& position, FooterType footer_type, float rotation,
                                           float height_offset) const {
    auto const flags = beam_flags;
    return supports->add_generated_footer_node(prefab_index, &position, footer_type, FooterConnectionStyle::simple, color, &flags, rotation,
                                               height_offset);
}

SupportBeam* Placement::add_beam(std::int32_t prefab_index, SupportNode* start, SupportNode* end, float size) const {
    auto const flags = beam_flags;
    return supports->add_generated_beam(prefab_index, start, end, BeamType::pipe, &flags, color, size, 0, 0);
}

SupportBeam* Placement::add_typed_beam(std::int32_t prefab_index, SupportNode* start, SupportNode* end, BeamType type,
                                         SupportFlag extra_flags, float width, float height, float roll) const {
    return add_beam_with_flags(prefab_index, start, end, type, beam_flags | extra_flags, width, height, roll);
}

SupportBeam* Placement::add_beam_with_flags(std::int32_t prefab_index, SupportNode* start, SupportNode* end, BeamType type,
                                              SupportFlag flags, float width, float height, float roll) const {
    return supports->add_generated_beam(prefab_index, start, end, type, &flags, color, width, height, roll);
}

void Placement::place_twisted_arc() const {
    auto const variant_offset = static_cast<std::uint32_t>(first_variant - 1);
    auto const distance = variant_offset > 4 ? TWISTED_180_DEFAULT_DISTANCE : TWISTED_180_DISTANCES[variant_offset];
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto* const connector = add_connector(prefab_index, rail_connector_kind_arc, size);
    if (connector->used_support_node_count < 4) {
        return;
    }
    auto* const first_rail_node = connector->support_node(1, true);
    auto const first = node_position(first_rail_node);
    auto* const second_rail_node = connector->support_node(2, true);
    auto const second = node_position(second_rail_node);
    auto const half_x = (second.x - first.x) * 0.5f;
    auto const half_y = (second.y - first.y) * 0.5f;
    auto const half_z = (second.z - first.z) * 0.5f;
    auto const center_x = first.x + half_x;
    auto const center_z = first.z + half_z;
    auto const& connector_frame = connector->placement.connector_frame;
    auto const axis_x = static_cast<float>(connector_frame.rows[0][0]);
    auto const axis_y = static_cast<float>(connector_frame.rows[1][0]);
    auto const axis_z = static_cast<float>(connector_frame.rows[2][0]);
    auto const base_angle = std::atan2(axis_x, -axis_z);
    auto height = first.y;
    if (terrain != nullptr) {
        engine::Vector3<float> query = {.x = center_x, .y = 0, .z = center_z};
        engine::Vector3<float> normal;
        terrain->height_and_normal_at(query, normal, false);
        height = first.y - query.y;
    }
    auto const center_y = first.y + half_y;
    auto const angle = base_angle + engine::radians(90.0f);
    auto const base_reach = static_cast<float>(distance * 0.5 + 1.6);
    auto extension = base_reach;
    if (height > 0.0f) {
        auto exponent = height * GENERATED_GROUND_DECAY;
        exponent = exponent / GENERATED_GROUND_SPAN;
        auto const decay = std::exp(exponent);
        auto const remaining = 1.0f - decay;
        extension = remaining * GENERATED_GROUND_SPAN + base_reach;
    }
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto const base_shift_x = base_reach * axis_x;
    auto const base_shift_y = base_reach * axis_y;
    auto const base_shift_z = base_reach * axis_z;
    engine::Vector3<float> const first_point = {.x = center_x - base_shift_x, .y = center_y - base_shift_y, .z = center_z - base_shift_z};
    engine::Vector3<float> const second_point = {.x = center_x + base_shift_x, .y = center_y + base_shift_y, .z = center_z + base_shift_z};
    auto const shift_x = extension * axis_x;
    auto const shift_y = extension * axis_y;
    auto const shift_z = extension * axis_z;
    engine::Vector3<float> const first_footer_point = {.x = center_x - shift_x, .y = center_y - shift_y, .z = center_z - shift_z};
    engine::Vector3<float> const second_footer_point = {.x = center_x + shift_x, .y = center_y + shift_y, .z = center_z + shift_z};
    auto* const first_free_node = supports->add_generated_free_node(prefab_index, &first_point);
    auto* const second_free_node = supports->add_generated_free_node(prefab_index, &second_point);
    auto* const first_footer = add_footer(prefab_index, first_footer_point, footer_type, angle, FOOTER_HEIGHT_OFFSET);
    auto* const second_footer = add_footer(prefab_index, second_footer_point, footer_type, angle, FOOTER_HEIGHT_OFFSET);
    add_beam(prefab_index, first_free_node, second_free_node, size);
    auto* const first_beam = add_beam(prefab_index, first_free_node, first_footer, size);
    auto* const second_beam = add_beam(prefab_index, second_free_node, second_footer, size);
    supports->add_generated_beam_nodes(prefab_index, first_beam, false, false, BEAM_NODE_MARGIN, BEAM_NODE_TRAILING_MARGIN, BEAM_NODE_SPACING);
    supports->add_generated_beam_nodes(prefab_index, second_beam, false, false, BEAM_NODE_MARGIN, BEAM_NODE_TRAILING_MARGIN, BEAM_NODE_SPACING);
}

void Placement::place_twisted_single() const {
    auto const variant_offset = static_cast<std::uint32_t>(first_variant - 1);
    auto const size = variant_offset > 2 ? 0.6096f : TWISTED_SINGLE_SIZES[variant_offset];
    auto const prefab_index = add_prefab_object();
    auto* const connector = add_connector(prefab_index, rail_connector_kind_twisted_single, size);
    if (connector->used_support_node_count < 1) {
        return;
    }
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto* const rail_node = connector->support_node(0, true);
    auto const position = node_position(rail_node);
    auto const heading = static_cast<float>(connector->connector_frame_heading());
    auto* const footer = add_footer(prefab_index, position, footer_type, heading, FOOTER_HEIGHT_OFFSET);
    auto* const beam = add_sized_beam(prefab_index, rail_node, footer, BeamType::pipe, beam_flags, size, size, 0);
    supports->add_generated_beam_nodes(prefab_index, beam, false, false, 12.0f, 1.0f, 12.0f);
}

void Placement::place_twisted_double() const {
    auto const variant_offset = static_cast<std::uint32_t>(first_variant - 1);
    auto const size = variant_offset > 4 ? TWISTED_90_DEFAULT_SIZE : TWISTED_90_SIZES[variant_offset];
    auto const prefab_index = add_prefab_object();
    auto* const connector = add_connector(prefab_index, rail_connector_kind_twisted_single, size);
    if (connector->used_support_node_count < 1) {
        return;
    }
    auto* const rail_node = connector->support_node(0, true);
    auto const position = node_position(rail_node);
    auto const heading = static_cast<float>(connector->connector_frame_heading());
    auto const& connector_frame = connector->placement.connector_frame;
    auto axis_x = static_cast<float>(connector_frame.rows[0][0]);
    auto axis_y = static_cast<float>(connector_frame.rows[1][0]);
    auto axis_z = static_cast<float>(connector_frame.rows[2][0]);
    if (frame_yaw < 0.0) {
        axis_x = -axis_x;
        axis_y = -axis_y;
        axis_z = -axis_z;
    }
    auto factor = 0.0f;
    if (third_variant == 0) {
        auto height = position.y;
        if (terrain != nullptr) {
            engine::Vector3<float> ground = {.x = position.x, .y = 0, .z = position.z};
            engine::Vector3<float> normal;
            terrain->height_and_normal_at(ground, normal, false);
            height = height - ground.y;
        }
        factor = height > FLT_EPSILON ? std::exp(-7.0f / height) * 5.0f + 0.7f : 0.7f;
    } else {
        factor = height_above_terrain_blend(position, terrain, engine::radians(20.0f), 20.0f);
    }
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto const shift_x = axis_x * factor;
    auto const shift_y = axis_y * factor;
    auto const shift_z = axis_z * factor;
    engine::Vector3<float> const raised = {.x = position.x + shift_x, .y = position.y + shift_y, .z = shift_z + position.z};
    auto* const first_footer = add_footer(prefab_index, position, footer_type, heading, FOOTER_HEIGHT_OFFSET);
    auto* const first_beam = add_sized_beam(prefab_index, rail_node, first_footer, BeamType::pipe, beam_flags, size,
                                            size, 0);
    auto const length = first_beam->length();
    supports->add_generated_beam_nodes(prefab_index, first_beam, false, false, 12.0f, 2.0f, 12.0f);
    if (!(length >= 3.0f)) {
        return;
    }
    auto const ratio = 2.0f / length;
    auto* const node = supports->add_ungenerated_beam_node(prefab_index, first_beam, ratio);
    engine::Vector3<float> query = {.x = raised.x, .y = 0, .z = raised.z};
    engine::Vector3<float> normal;
    terrain->height_and_normal_at(query, normal, false);
    auto const ground = FOOTER_HEIGHT_OFFSET + query.y;
    auto const first_sample = node_position(node);
    auto const vertical = first_sample.y - ground;
    auto const second_sample = node_position(node);
    auto const horizontal_x = second_sample.x - raised.x;
    auto const squared_x = horizontal_x * horizontal_x;
    auto const third_sample = node_position(node);
    auto const horizontal_z = third_sample.z - raised.z;
    auto const squared_z = horizontal_z * horizontal_z;
    auto const horizontal = std::sqrt(squared_x + squared_z);
    auto const slope = std::atan2(vertical, horizontal);
    if (!(static_cast<double>(slope) >= engine::radians(30.0))) {
        return;
    }
    auto* const second_footer = add_footer(prefab_index, raised, footer_type, heading, FOOTER_HEIGHT_OFFSET);
    auto* const second_beam = add_sized_beam(prefab_index, node, second_footer, BeamType::pipe, beam_flags, size,
                                             size, 0);
    supports->add_generated_beam_nodes(prefab_index, second_beam, false, false, 4.0f, 2.0f, 12.0f);
}

void Placement::place_dive_arc_type_b() const {
    auto const variant_offset = static_cast<std::uint32_t>(first_variant - 1);
    auto const distance = variant_offset > 3 ? TWISTED_180_DEFAULT_DISTANCE : DIVE_ARC_TYPE_B_DISTANCES[variant_offset];
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto* const connector = add_connector(prefab_index, rail_connector_kind_arc, size);
    if (connector->used_support_node_count < 4) {
        return;
    }
    auto* const first_rail_node = connector->support_node(1, true);
    auto const first = node_position(first_rail_node);
    auto* const second_rail_node = connector->support_node(2, true);
    auto const second = node_position(second_rail_node);
    auto const half_x = (second.x - first.x) * 0.5f;
    auto const half_y = (second.y - first.y) * 0.5f;
    auto const half_z = (second.z - first.z) * 0.5f;
    auto const center_x = first.x + half_x;
    auto const center_z = first.z + half_z;
    auto const& connector_frame = connector->placement.connector_frame;
    auto const axis_x = static_cast<float>(connector_frame.rows[0][0]);
    auto const axis_y = static_cast<float>(connector_frame.rows[1][0]);
    auto const axis_z = static_cast<float>(connector_frame.rows[2][0]);
    auto const base_angle = std::atan2(axis_x, -axis_z);
    auto height = first.y;
    if (terrain != nullptr) {
        engine::Vector3<float> query = {.x = center_x, .y = 0, .z = center_z};
        engine::Vector3<float> normal;
        terrain->height_and_normal_at(query, normal, false);
        height = first.y - query.y;
    }
    auto const center_y = first.y + half_y;
    auto const angle = base_angle + engine::radians(90.0f);
    auto const length = static_cast<float>(std::max(distance * 3.0, 1.0));
    auto const inset = static_cast<float>(std::max(static_cast<double>(length) * 0.5 + distance * -0.75, 0.0));
    auto const ratio = ((inset * -2.0f + length) * 0.5f) / length;
    auto extension = inset;
    if (height > 0.0f) {
        auto exponent = height * GENERATED_GROUND_DECAY;
        exponent = exponent / GENERATED_GROUND_SPAN;
        auto const decay = std::exp(exponent);
        auto const remaining = 1.0f - decay;
        extension = remaining * GENERATED_GROUND_SPAN + inset;
    }
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto const half_length = length * 0.5f;
    auto const base_shift_x = half_length * axis_x;
    auto const base_shift_y = half_length * axis_y;
    auto const base_shift_z = half_length * axis_z;
    engine::Vector3<float> const first_point = {.x = center_x - base_shift_x, .y = center_y - base_shift_y, .z = center_z - base_shift_z};
    engine::Vector3<float> const second_point = {.x = center_x + base_shift_x, .y = center_y + base_shift_y, .z = center_z + base_shift_z};
    auto const shift_x = extension * axis_x;
    auto const shift_y = extension * axis_y;
    auto const shift_z = extension * axis_z;
    engine::Vector3<float> const first_footer_point = {.x = center_x - shift_x, .y = center_y - shift_y, .z = center_z - shift_z};
    engine::Vector3<float> const second_footer_point = {.x = center_x + shift_x, .y = center_y + shift_y, .z = center_z + shift_z};
    auto* const first_free_node = supports->add_generated_free_node(prefab_index, &first_point);
    auto* const second_free_node = supports->add_generated_free_node(prefab_index, &second_point);
    auto* const first_footer = add_footer(prefab_index, first_footer_point, footer_type, angle, FOOTER_HEIGHT_OFFSET);
    auto* const second_footer = add_footer(prefab_index, second_footer_point, footer_type, angle, FOOTER_HEIGHT_OFFSET);
    auto* const cross_beam = add_beam(prefab_index, first_free_node, second_free_node, size);
    auto* const first_split = supports->add_ungenerated_beam_node(prefab_index, cross_beam, ratio);
    auto* const second_split = supports->add_ungenerated_beam_node(prefab_index, cross_beam, 1.0f - ratio);
    auto* const first_beam = add_beam(prefab_index, first_split, first_footer, size);
    auto* const second_beam = add_beam(prefab_index, second_split, second_footer, size);
    supports->add_generated_beam_nodes(prefab_index, first_beam, false, false, BEAM_NODE_MARGIN, BEAM_NODE_TRAILING_MARGIN, BEAM_NODE_SPACING);
    supports->add_generated_beam_nodes(prefab_index, second_beam, false, false, BEAM_NODE_MARGIN, BEAM_NODE_TRAILING_MARGIN, BEAM_NODE_SPACING);
}

void Placement::place_four_d_single() const {
    auto const variant_offset = static_cast<std::uint32_t>(first_variant - 1);
    auto const size = variant_offset > 2 ? TWISTED_90_DEFAULT_SIZE : FOUR_D_SINGLE_SIZES[variant_offset];
    auto const prefab_index = add_prefab_object();
    auto const flags = beam_flags;
    auto const marked_flags = flags | SupportFlag::absolute_roll;
    if (style_query) {
        auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
        auto* const connector = add_connector(prefab_index, rail_connector_kind_four_d_styled, size);
        auto* const first_rail_node = connector->support_node(0, true);
        auto* const second_rail_node = connector->support_node(1, true);
        auto const position = node_position(second_rail_node);
        auto const heading = static_cast<float>(connector->connector_frame_heading());
        auto* const footer = supports->add_generated_footer_node(prefab_index, &position, footer_type, FooterConnectionStyle::extended_b, color,
                                                                  &flags, heading, FOOTER_HEIGHT_OFFSET);
        add_sized_beam(prefab_index, first_rail_node, second_rail_node, BeamType::pipe, marked_flags, size, size, 0);
        auto const rail_height = node_position(second_rail_node).y;
        auto const footer_height = node_position(footer).y;
        if (!(rail_height > footer_height + 0.1f)) {
            return;
        }
        auto* const beam = add_sized_beam(prefab_index, second_rail_node, footer, BeamType::pipe, marked_flags, size, size, 0);
        supports->add_generated_beam_nodes(prefab_index, beam, false, false, 4.0f, 2.0f, 12.0f);
        return;
    }
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto* const connector = add_connector(prefab_index, rail_connector_kind_four_d, size);
    auto* const rail_node = connector->support_node(2, true);
    auto const position = node_position(rail_node);
    auto const heading = static_cast<float>(connector->connector_frame_heading());
    auto* const footer = supports->add_generated_footer_node(prefab_index, &position, footer_type, FooterConnectionStyle::extended_b, color,
                                                              &flags, heading, FOOTER_HEIGHT_OFFSET);
    auto* const beam = add_sized_beam(prefab_index, rail_node, footer, BeamType::pipe, marked_flags, size, size, 0);
    supports->add_generated_beam_nodes(prefab_index, beam, false, false, 4.0f, 2.0f, 12.0f);
}

void Placement::place_four_d_180_degrees() const {
    auto const distance = four_d_distance();
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto* const connector = add_connector(prefab_index, rail_connector_kind_four_d, size);
    auto const flags = beam_flags;
    auto const marked_flags = flags | SupportFlag::absolute_roll;
    auto count = connector->used_support_node_count;
    if (count == 4) {
        auto* const first_rail_node = connector->support_node(2, true);
        auto* const second_rail_node = connector->support_node(3, true);
        add_sized_beam(prefab_index, first_rail_node, second_rail_node, BeamType::pipe, marked_flags, FOUR_D_BRACE_SIZE,
                       FOUR_D_BRACE_SIZE, 0);
        count = connector->used_support_node_count;
    } else if (count == 6) {
        auto* const first_rail_node = connector->support_node(2, true);
        auto* const second_rail_node = connector->support_node(3, true);
        add_sized_beam(prefab_index, first_rail_node, second_rail_node, BeamType::pipe, marked_flags, FOUR_D_BRACE_SIZE,
                       FOUR_D_BRACE_SIZE, 0);
        auto* const third_rail_node = connector->support_node(4, true);
        auto* const fourth_rail_node = connector->support_node(5, true);
        add_sized_beam(prefab_index, third_rail_node, fourth_rail_node, BeamType::pipe, marked_flags, FOUR_D_BRACE_SIZE,
                       FOUR_D_BRACE_SIZE, 0);
        count = connector->used_support_node_count;
    }
    if (count < 2) {
        return;
    }
    auto const reach_base = static_cast<float>(distance * 0.5 + FOUR_D_REACH_OFFSET);
    auto const reach = static_cast<float>(distance * 1.25 + static_cast<double>(reach_base));
    auto* const first_rail_node = connector->support_node(0, true);
    auto* const second_rail_node = connector->support_node(1, true);
    auto const first = node_position(first_rail_node);
    auto const second = node_position(second_rail_node);
    auto const mid_x = (first.x + second.x) * 0.5f;
    auto const mid_y = (first.y + second.y) * 0.5f;
    auto const mid_z = (first.z + second.z) * 0.5f;
    engine::Vector3<float> const delta = {.x = second.x - first.x, .y = second.y - first.y, .z = second.z - first.z};
    auto const direction = engine::normalized(delta);
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto const outer_shift_x = direction.x * reach;
    auto const outer_shift_y = direction.y * reach;
    auto const outer_shift_z = direction.z * reach;
    engine::Vector3<float> const outer = {.x = mid_x + outer_shift_x, .y = mid_y + outer_shift_y, .z = mid_z + outer_shift_z};
    auto* const outer_free_node = supports->add_generated_free_node(prefab_index, &outer);
    add_sized_beam(prefab_index, first_rail_node, outer_free_node, BeamType::pipe, marked_flags, size, size, 0);
    auto const inner_shift_x = direction.x * reach_base;
    auto const inner_shift_y = direction.y * reach_base;
    auto const inner_shift_z = direction.z * reach_base;
    auto const raise = static_cast<float>(distance * 0.5 + FOUR_D_HEIGHT_OFFSET);
    engine::Vector3<float> const inner = {.x = (mid_x + inner_shift_x) + 0.0f, .y = (mid_y + inner_shift_y) + raise, .z = (mid_z + inner_shift_z) + 0.0f};
    auto* const inner_free_node = supports->add_generated_free_node(prefab_index, &inner);
    auto const heading = static_cast<float>(connector->connector_frame_heading());
    auto* const first_footer = supports->add_generated_footer_node(prefab_index, &inner, footer_type, FooterConnectionStyle::extended_b, color,
                                                                    &flags, heading, FOOTER_HEIGHT_OFFSET);
    auto const free_brace_size = static_cast<float>(std::min(distance + 0x1.381d7dbf487fcp-3, FOUR_FEET));
    auto* const first_beam = add_sized_beam(prefab_index, first_footer, inner_free_node, BeamType::pipe, marked_flags,
                                            free_brace_size, free_brace_size, 0);
    supports->add_generated_beam_nodes(prefab_index, first_beam, false, false, 2.0f, 2.0f, 12.0f);
    auto const blend = height_above_terrain_blend(second, terrain, engine::radians(25.0f), FOUR_D_BLEND_SCALE);
    auto const blend_x = direction.x * blend;
    auto const blend_y = direction.y * blend;
    auto const blend_z = direction.z * blend;
    engine::Vector3<float> const lowered = {.x = outer.x + blend_x, .y = blend_y + outer.y, .z = blend_z + outer.z};
    auto* const second_footer = supports->add_generated_footer_node(prefab_index, &lowered, footer_type, FooterConnectionStyle::extended_b,
                                                                     color, &flags, heading, FOOTER_HEIGHT_OFFSET);
    auto* const second_beam = add_sized_beam(prefab_index, second_footer, outer_free_node, BeamType::pipe, marked_flags,
                                             size, size, 0);
    supports->add_generated_beam_nodes(prefab_index, second_beam, false, false, 2.0f, 2.0f, 12.0f);
    auto const cross_brace_size = static_cast<float>(std::max(distance + FOUR_D_CROSS_BRACE_MARGIN, 0.254));
    supports->add_generated_cross_braces(prefab_index, first_beam, second_beam, static_cast<std::uint8_t>(placement_value), color,
                                         dims_tunnel, 12.0f, cross_brace_size, FOUR_D_CROSS_BRACE_ROLL, size);
}

void Placement::place_four_d_structure_a() const {
    auto const distance = four_d_distance();
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto* const connector = add_connector(prefab_index, rail_connector_kind_four_d_structure_a, size);
    auto const raw_heading = connector->connector_frame_heading();
    auto const braced_flags = beam_flags | SupportFlag::absolute_roll;
    auto const count = add_structure_braces(connector, prefab_index, braced_flags);
    if (count < 2) {
        return;
    }
    auto const heading = static_cast<float>(raw_heading);
    auto const reach = static_cast<float>(distance * 0.5 + FOUR_D_REACH_OFFSET);
    auto* const first_rail_node = connector->support_node(0, true);
    auto* const second_rail_node = connector->support_node(1, true);
    auto const first = node_position(first_rail_node);
    auto const second = node_position(second_rail_node);
    engine::Vector3<float> const delta = {.x = second.x - first.x, .y = second.y - first.y, .z = second.z - first.z};
    auto const direction = engine::normalized(delta);
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto const mid_x = (second.x + first.x) * 0.5f;
    auto const mid_y = (second.y + first.y) * 0.5f;
    auto const mid_z = (second.z + first.z) * 0.5f;
    auto const shift_x = direction.x * reach;
    auto const shift_y = direction.y * reach;
    auto const shift_z = direction.z * reach;
    engine::Vector3<float> const first_point = {.x = mid_x + shift_x, .y = mid_y + shift_y, .z = mid_z + shift_z};
    engine::Vector3<float> const second_point = {.x = mid_x - shift_x, .y = mid_y - shift_y, .z = mid_z - shift_z};
    auto* const first_free_node = supports->add_generated_free_node(prefab_index, &first_point);
    auto* const second_free_node = supports->add_generated_free_node(prefab_index, &second_point);
    auto const flags = beam_flags;
    auto* const first_footer = supports->add_generated_footer_node(prefab_index, &first_point, footer_type, FooterConnectionStyle::extended_b,
                                                                    color, &flags, heading, FOOTER_HEIGHT_OFFSET);
    auto* const second_footer = supports->add_generated_footer_node(prefab_index, &second_point, footer_type, FooterConnectionStyle::extended_b,
                                                                     color, &flags, heading, FOOTER_HEIGHT_OFFSET);
    auto* const cross_beam = add_sized_beam(prefab_index, first_free_node, second_free_node, BeamType::pipe, flags, size,
                                            size, 0);
    auto* const first_beam = add_sized_beam(prefab_index, first_free_node, first_footer, BeamType::pipe, braced_flags,
                                            size, size, 0);
    auto* const second_beam = add_sized_beam(prefab_index, second_free_node, second_footer, BeamType::pipe, braced_flags,
                                             size, size, 0);
    supports->add_generated_beam_nodes(prefab_index, cross_beam, true, true, size, size, 12.0f);
    supports->add_generated_beam_nodes(prefab_index, first_beam, false, false, size, 4.0f, 12.0f);
    supports->add_generated_beam_nodes(prefab_index, second_beam, false, false, size, 4.0f, 12.0f);
    auto const cross_brace_size =
        static_cast<float>(std::max(distance + FOUR_D_CROSS_BRACE_MARGIN, FOUR_D_NINETY_CROSS_BRACE_MINIMUM));
    supports->add_generated_cross_braces(prefab_index, first_beam, second_beam, static_cast<std::uint8_t>(placement_value), color,
                                         dims_tunnel, 12.0f, cross_brace_size, FOUR_D_CROSS_BRACE_ROLL, size);
}

void Placement::place_four_d_structure_b() const {
    auto const distance = four_d_distance();
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto* const connector = add_connector(prefab_index, rail_connector_kind_four_d_structure_a, size);
    auto const raw_heading = connector->connector_frame_heading();
    auto const braced_flags = beam_flags | SupportFlag::absolute_roll;
    auto const count = add_structure_braces(connector, prefab_index, braced_flags);
    if (count < 2) {
        return;
    }
    auto const wide_size = static_cast<float>(distance + 0x1.381d7d8p-3);
    auto const heading = static_cast<float>(raw_heading);
    auto const reach = static_cast<float>(distance * 0.5 + FOUR_D_REACH_OFFSET);
    auto* const first_rail_node = connector->support_node(0, true);
    auto* const second_rail_node = connector->support_node(1, true);
    auto const first = node_position(first_rail_node);
    auto const second = node_position(second_rail_node);
    engine::Vector3<float> const delta = {.x = second.x - first.x, .y = second.y - first.y, .z = second.z - first.z};
    auto const direction = engine::normalized(delta);
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto const mid_x = (second.x + first.x) * 0.5f;
    auto const mid_y = (second.y + first.y) * 0.5f;
    auto const mid_z = (second.z + first.z) * 0.5f;
    auto const shift_x = direction.x * reach;
    auto const shift_y = direction.y * reach;
    auto const shift_z = direction.z * reach;
    engine::Vector3<float> const first_point = {.x = mid_x + shift_x, .y = mid_y + shift_y, .z = mid_z + shift_z};
    engine::Vector3<float> const second_point = {.x = mid_x - shift_x, .y = mid_y - shift_y, .z = mid_z - shift_z};
    auto* const first_free_node = supports->add_generated_free_node(prefab_index, &first_point);
    auto* const second_free_node = supports->add_generated_free_node(prefab_index, &second_point);
    auto const flags = beam_flags;
    auto* const first_footer = supports->add_generated_footer_node(prefab_index, &first_point, footer_type, FooterConnectionStyle::extended_b,
                                                                    color, &flags, heading, FOOTER_HEIGHT_OFFSET);
    auto* const second_footer = supports->add_generated_footer_node(prefab_index, &second_point, footer_type, FooterConnectionStyle::extended_b,
                                                                     color, &flags, heading, FOOTER_HEIGHT_OFFSET);
    auto* const cross_beam = add_sized_beam(prefab_index, first_free_node, second_free_node, BeamType::pipe, flags,
                                            wide_size, wide_size, 0);
    cross_beam->start_extension = size;
    cross_beam->end_extension = size;
    auto* const first_beam = add_sized_beam(prefab_index, first_free_node, first_footer, BeamType::pipe, braced_flags,
                                            size, size, 0);
    first_beam->start_extension = wide_size;
    auto* const second_beam = add_sized_beam(prefab_index, second_free_node, second_footer, BeamType::pipe, braced_flags,
                                             size, size, 0);
    second_beam->start_extension = wide_size;
    auto const doubled = static_cast<float>(distance + distance);
    supports->add_generated_beam_nodes(prefab_index, cross_beam, true, true, doubled, doubled, 12.0f);
    auto const inset = static_cast<float>(distance + static_cast<double>(wide_size));
    supports->add_generated_beam_nodes(prefab_index, first_beam, false, false, inset, 4.0f, 12.0f);
    supports->add_generated_beam_nodes(prefab_index, second_beam, false, false, inset, 4.0f, 12.0f);
    auto const cross_brace_size =
        static_cast<float>(std::max(distance + FOUR_D_CROSS_BRACE_MARGIN, FOUR_D_NINETY_CROSS_BRACE_MINIMUM));
    supports->add_generated_cross_braces(prefab_index, first_beam, second_beam, static_cast<std::uint8_t>(placement_value), color,
                                         dims_tunnel, 12.0f, cross_brace_size, FOUR_D_CROSS_BRACE_ROLL, size);
}

void Placement::place_suspended_single() const {
    auto const distance = suspended_distance();
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto* const connector = add_connector(prefab_index, rail_connector_kind_suspended, size);
    if (connector->used_support_node_count < 3) {
        return;
    }
    auto const reach = static_cast<float>(distance * 0.5 + SUSPENDED_REACH_OFFSET);
    auto* const first_rail_node = connector->support_node(0, true);
    auto* const second_rail_node = connector->support_node(1, true);
    auto* const third_rail_node = connector->support_node(2, true);
    auto const first = node_position(first_rail_node);
    auto const third = node_position(third_rail_node);
    auto const mid_x = (first.x + third.x) * 0.5f;
    auto const mid_y = (first.y + third.y) * 0.5f;
    auto const mid_z = (first.z + third.z) * 0.5f;
    engine::Vector3<float> const delta = {.x = first.x - third.x, .y = first.y - third.y, .z = first.z - third.z};
    auto const direction = engine::normalized(delta);
    auto const shift_x = direction.x * reach;
    auto const shift_y = direction.y * reach;
    auto const shift_z = direction.z * reach;
    engine::Vector3<float> const base = {.x = mid_x + shift_x, .y = mid_y + shift_y, .z = mid_z + shift_z};
    engine::Vector3<float> const hanger = {.x = base.x + 0.0f, .y = base.y + SUSPENDED_COLUMN_HEIGHT, .z = base.z + 0.0f};
    auto const second = node_position(second_rail_node);
    engine::Vector3<float> const side = {.x = second.x + 0.0f, .y = second.y + SUSPENDED_COLUMN_HEIGHT, .z = second.z + 0.0f};
    auto* const base_free_node = supports->add_generated_free_node(prefab_index, &base);
    auto* const hanger_free_node = supports->add_generated_free_node(prefab_index, &hanger);
    auto* const side_free_node = supports->add_generated_free_node(prefab_index, &side);
    auto* const rail_node = connector->support_node(2, true);
    auto const flags = beam_flags;
    auto* const column_beam = add_sized_beam(prefab_index, rail_node, base_free_node, BeamType::i_beam, flags,
                                             SUSPENDED_COLUMN_WIDTH, SUSPENDED_COLUMN_HEIGHT, 0);
    column_beam->set_offsets(0, 0, SUSPENDED_HANGER_RAISE, SUSPENDED_HANGER_RAISE);
    auto const half_distance = static_cast<float>(distance * 0.5);
    column_beam->end_extension = half_distance;
    auto const heading = static_cast<float>(connector->connector_frame_heading());
    auto* const footer = supports->add_generated_footer_node(prefab_index, &base, FooterType::steel_box, FooterConnectionStyle::extended_b, color, &flags,
                                                              heading, FOOTER_HEIGHT_OFFSET);
    auto const marked_flags = flags | SupportFlag::absolute_roll;
    auto* const footer_beam = add_sized_beam(prefab_index, footer, base_free_node, BeamType::pipe, marked_flags, size,
                                             size, heading);
    supports->add_generated_beam_nodes(prefab_index, footer_beam, false, false, 8.0f, 8.0f, 12.0f);
    auto const roll = heading + engine::radians(90.0f);
    auto* const arm_beam = add_sized_beam(prefab_index, base_free_node, hanger_free_node, BeamType::i_beam, marked_flags,
                                          SUSPENDED_ARM_WIDTH, half_distance, roll);
    arm_beam->start_extension = SUSPENDED_ARM_EXTENSION;
    arm_beam->end_extension = SUSPENDED_ARM_EXTENSION;
    arm_beam->flags |= suspended_beam_flags;
    auto* const side_beam = add_sized_beam(prefab_index, second_rail_node, side_free_node, BeamType::i_beam, marked_flags,
                                           SUSPENDED_ARM_WIDTH, SUSPENDED_COLUMN_WIDTH, roll);
    side_beam->start_extension = SUSPENDED_ARM_EXTENSION;
    side_beam->end_extension = SUSPENDED_ARM_EXTENSION;
    side_beam->flags |= suspended_beam_flags;
}

void Placement::place_suspended_double() const {
    auto const variant_offset = static_cast<std::uint32_t>(first_variant - 1);
    auto const distance = variant_offset > 3 ? THREE_FEET : SUSPENDED_DOUBLE_DISTANCES[variant_offset];
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto* const connector = add_connector(prefab_index, rail_connector_kind_suspended, size);
    if (connector->used_support_node_count < 3) {
        return;
    }
    auto const reach = static_cast<float>(distance * 0.5 + SUSPENDED_REACH_OFFSET);
    auto* const first_rail_node = connector->support_node(0, true);
    auto* const second_rail_node = connector->support_node(1, true);
    auto* const third_rail_node = connector->support_node(2, true);
    auto const first = node_position(first_rail_node);
    auto const third = node_position(third_rail_node);
    auto const mid_x = (first.x + third.x) * 0.5f;
    auto const mid_y = (first.y + third.y) * 0.5f;
    auto const mid_z = (first.z + third.z) * 0.5f;
    engine::Vector3<float> const delta = {.x = first.x - third.x, .y = first.y - third.y, .z = first.z - third.z};
    auto const direction = engine::normalized(delta);
    auto const shift_x = direction.x * reach;
    auto const shift_y = direction.y * reach;
    auto const shift_z = direction.z * reach;
    engine::Vector3<float> const base = {.x = mid_x + shift_x, .y = mid_y + shift_y, .z = mid_z + shift_z};
    engine::Vector3<float> const mirrored = {.x = mid_x - shift_x, .y = mid_y - shift_y, .z = mid_z - shift_z};
    engine::Vector3<float> const hanger = {.x = base.x + 0.0f, .y = base.y + SUSPENDED_COLUMN_HEIGHT, .z = base.z + 0.0f};
    engine::Vector3<float> const mirrored_hanger = {.x = mirrored.x + 0.0f, .y = mirrored.y + SUSPENDED_COLUMN_HEIGHT, .z = mirrored.z + 0.0f};
    auto const second = node_position(second_rail_node);
    engine::Vector3<float> const side = {.x = second.x + 0.0f, .y = second.y + SUSPENDED_COLUMN_HEIGHT, .z = second.z + 0.0f};
    auto* const base_free_node = supports->add_generated_free_node(prefab_index, &base);
    auto* const mirrored_free_node = supports->add_generated_free_node(prefab_index, &mirrored);
    auto* const hanger_free_node = supports->add_generated_free_node(prefab_index, &hanger);
    auto* const mirrored_hanger_free_node = supports->add_generated_free_node(prefab_index, &mirrored_hanger);
    auto* const side_free_node = supports->add_generated_free_node(prefab_index, &side);
    auto const flags = beam_flags;
    auto* const column_beam = add_sized_beam(prefab_index, mirrored_free_node, base_free_node, BeamType::i_beam, flags,
                                             SUSPENDED_COLUMN_WIDTH, SUSPENDED_COLUMN_HEIGHT, 0);
    column_beam->set_offsets(0, 0, SUSPENDED_HANGER_RAISE, SUSPENDED_HANGER_RAISE);
    auto const half_distance = static_cast<float>(distance * 0.5);
    column_beam->start_extension = half_distance;
    column_beam->end_extension = half_distance;
    auto const heading = static_cast<float>(connector->connector_frame_heading());
    auto* const footer = supports->add_generated_footer_node(prefab_index, &base, FooterType::steel_box, FooterConnectionStyle::extended_b, color, &flags,
                                                              heading, FOOTER_HEIGHT_OFFSET);
    auto* const mirrored_footer = supports->add_generated_footer_node(prefab_index, &mirrored, FooterType::steel_box, FooterConnectionStyle::extended_b,
                                                                       color, &flags, heading, FOOTER_HEIGHT_OFFSET);
    auto const marked_flags = flags | SupportFlag::absolute_roll;
    auto* const footer_beam = add_sized_beam(prefab_index, footer, base_free_node, BeamType::pipe, marked_flags, size,
                                             size, heading);
    auto* const mirrored_footer_beam = add_sized_beam(prefab_index, mirrored_footer, mirrored_free_node, BeamType::pipe,
                                                      marked_flags, size, size, heading);
    supports->add_generated_beam_nodes(prefab_index, footer_beam, false, false, 8.0f, 8.0f, 12.0f);
    supports->add_generated_beam_nodes(prefab_index, mirrored_footer_beam, false, false, 8.0f, 8.0f, 12.0f);
    auto const roll = heading + engine::radians(90.0f);
    auto* const arm_beam = add_sized_beam(prefab_index, base_free_node, hanger_free_node, BeamType::i_beam, marked_flags,
                                          SUSPENDED_ARM_WIDTH, half_distance, roll);
    arm_beam->start_extension = SUSPENDED_ARM_EXTENSION;
    arm_beam->end_extension = SUSPENDED_ARM_EXTENSION;
    arm_beam->flags |= suspended_beam_flags;
    auto* const mirrored_arm_beam = add_sized_beam(prefab_index, mirrored_free_node, mirrored_hanger_free_node,
                                                   BeamType::i_beam, marked_flags, SUSPENDED_ARM_WIDTH, half_distance, roll);
    mirrored_arm_beam->start_extension = SUSPENDED_ARM_EXTENSION;
    mirrored_arm_beam->end_extension = SUSPENDED_ARM_EXTENSION;
    mirrored_arm_beam->flags |= suspended_beam_flags;
    auto* const side_beam = add_sized_beam(prefab_index, second_rail_node, side_free_node, BeamType::i_beam, marked_flags,
                                           SUSPENDED_ARM_WIDTH, SUSPENDED_COLUMN_WIDTH, roll);
    side_beam->start_extension = SUSPENDED_ARM_EXTENSION;
    side_beam->end_extension = SUSPENDED_ARM_EXTENSION;
    side_beam->flags |= suspended_beam_flags;
}

void Placement::place_suspended_90_degrees() const {
    auto const distance = suspended_distance();
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto* const connector = add_connector(prefab_index, rail_connector_kind_suspended_ninety, size);
    if (connector->used_support_node_count < 2) {
        return;
    }
    auto const reach = static_cast<float>(distance * 0.5 + SUSPENDED_REACH_OFFSET);
    auto* const first_rail_node = connector->support_node(0, true);
    auto* const second_rail_node = connector->support_node(1, true);
    auto const first = node_position(first_rail_node);
    auto const second = node_position(second_rail_node);
    engine::Vector3<float> const delta = {.x = second.x - first.x, .y = second.y - first.y, .z = second.z - first.z};
    auto const direction = engine::normalized(delta);
    auto const shift_x = direction.x * reach;
    auto const shift_y = direction.y * reach;
    auto const shift_z = direction.z * reach;
    engine::Vector3<float> const base = {.x = first.x + shift_x, .y = first.y + shift_y, .z = first.z + shift_z};
    engine::Vector3<float> const hanger = {.x = base.x + 0.0f, .y = base.y + SUSPENDED_HANGER_RAISE, .z = base.z + 0.0f};
    engine::Vector3<float> const dropped = {.x = base.x, .y = base.y + -0.3048f, .z = base.z};
    auto* const base_free_node = supports->add_generated_free_node(prefab_index, &base);
    auto* const hanger_free_node = supports->add_generated_free_node(prefab_index, &hanger);
    auto* const dropped_free_node = supports->add_generated_free_node(prefab_index, &dropped);
    auto const flags = beam_flags;
    auto* const column_beam = add_sized_beam(prefab_index, first_rail_node, base_free_node, BeamType::i_beam, flags,
                                             SUSPENDED_COLUMN_WIDTH, SUSPENDED_COLUMN_HEIGHT, 0);
    auto const half_distance = static_cast<float>(distance * 0.5);
    column_beam->end_extension = half_distance;
    auto const heading = static_cast<float>(connector->connector_frame_heading());
    auto* const footer = supports->add_generated_footer_node(prefab_index, &base, FooterType::steel_box, FooterConnectionStyle::extended_b, color, &flags,
                                                              heading, FOOTER_HEIGHT_OFFSET);
    auto const marked_flags = flags | SupportFlag::absolute_roll;
    auto* const footer_beam = add_sized_beam(prefab_index, footer, dropped_free_node, BeamType::pipe, marked_flags, size,
                                             size, heading);
    supports->add_generated_beam_nodes(prefab_index, footer_beam, false, false, 8.0f, 8.0f, 12.0f);
    auto const roll = heading + engine::radians(90.0f);
    auto* const arm_beam = add_sized_beam(prefab_index, dropped_free_node, hanger_free_node, BeamType::i_beam,
                                          marked_flags, SUSPENDED_ARM_WIDTH, half_distance, roll);
    arm_beam->start_extension = SUSPENDED_ARM_EXTENSION;
    arm_beam->end_extension = SUSPENDED_ARM_EXTENSION;
    arm_beam->flags |= suspended_beam_flags;
}

void Placement::place_inverted_catwalk_frame() const {
    auto const prefab_index = add_prefab_object();
    auto const shape = catwalk_shape(supports->coaster->style->style_id);
    auto* const connector = add_connector(prefab_index, rail_connector_kind_catwalk, 0.0f);
    if (connector->used_support_node_count < 1) {
        return;
    }
    engine::Matrix4x3rm<float> track_frame;
    engine::convert<float>(*connector->placement_track_frame(), track_frame);
    auto const forward_x = track_frame.rows[0][2];
    auto const up_y = -track_frame.rows[1][2];
    auto const forward_z = track_frame.rows[2][2];
    auto const horizontal = std::sqrt(forward_x * forward_x + forward_z * forward_z);
    auto const pitch = std::atan2(up_y, horizontal);
    auto const yaw = std::atan2(-forward_x, forward_z);
    auto const limited_pitch = std::min(std::fabs(pitch), engine::radians(80.0f));
    auto const drop = shape.drop / std::cos(limited_pitch);
    engine::Vector3<float> const first_local = {.x = static_cast<float>(shape.span * -0.5), .y = shape.height, .z = 0};
    engine::Vector3<float> first_top;
    engine::transform_point_matrix4x3rm_dispatched(track_frame, first_local, first_top);
    engine::Vector3<float> const second_local = {.x = static_cast<float>(shape.span * 0.5), .y = shape.height, .z = 0};
    engine::Vector3<float> second_top;
    engine::transform_point_matrix4x3rm_dispatched(track_frame, second_local, second_top);
    engine::Vector3<float> const first_bottom = {.x = first_top.x, .y = first_top.y - drop, .z = first_top.z};
    engine::Vector3<float> const second_bottom = {.x = second_top.x, .y = second_top.y - drop, .z = second_top.z};
    auto* const first_top_node = supports->add_generated_free_node(prefab_index, &first_top);
    auto* const second_top_node = supports->add_generated_free_node(prefab_index, &second_top);
    auto* const first_bottom_node = supports->add_generated_free_node(prefab_index, &first_bottom);
    auto* const second_bottom_node = supports->add_generated_free_node(prefab_index, &second_bottom);
    auto const flags = beam_flags;
    add_sized_beam(prefab_index, first_top_node, second_top_node, BeamType::i_beam, flags, CATWALK_BEAM_SIZE, CATWALK_BEAM_SIZE, 0);
    add_sized_beam(prefab_index, first_bottom_node, second_bottom_node, BeamType::i_beam, flags, CATWALK_BEAM_SIZE,
                   CATWALK_BEAM_SIZE, 0);
    auto const marked_flags = flags | SupportFlag::absolute_roll;
    auto const roll = yaw + engine::radians(90.0f);
    add_sized_beam(prefab_index, first_top_node, first_bottom_node, BeamType::i_beam, marked_flags, CATWALK_BEAM_SIZE,
                   CATWALK_BEAM_SIZE, roll);
    add_sized_beam(prefab_index, second_top_node, second_bottom_node, BeamType::i_beam, marked_flags, CATWALK_BEAM_SIZE,
                   CATWALK_BEAM_SIZE, roll);
}

void Placement::place_rollbob_simple() const {
    auto const prefab_index = add_prefab_object();
    auto* const connector = add_connector(prefab_index, rail_connector_kind_rollbob, 0.0f);
    if (connector->used_support_node_count < 1) {
        return;
    }
    auto* const rail_node = connector->support_node(0, true);
    auto const position = node_position(rail_node);
    auto const raw_heading = connector->connector_frame_heading();
    engine::Vector3<float> query = {.x = position.x, .y = 0, .z = position.z};
    engine::Vector3<float> normal;
    terrain->height_and_normal_at(query, normal, false);
    auto const ground = query.y + -0.1f;
    auto const clearance = static_cast<double>(position.y - ground);
    engine::Vector3<float> const lowered = {.x = position.x, .y = ground, .z = position.z};
    auto* const free_node = supports->add_generated_free_node(prefab_index, &lowered);
    if (!(clearance >= 0.005)) {
        return;
    }
    auto const heading = static_cast<float>(raw_heading);
    add_sized_beam(prefab_index, rail_node, free_node, BeamType::box_beam, beam_flags | SupportFlag::absolute_roll,
                   0.07f, 0.04f, heading);
}

void Placement::place_four_d_90_degrees() const {
    auto const distance = four_d_distance();
    auto const prefab_index = add_prefab_object();
    auto const size = static_cast<float>(distance);
    auto const styled = style_query;
    auto* const connector = add_connector(prefab_index, styled ? rail_connector_kind_four_d_styled : rail_connector_kind_four_d_ninety, size);
    auto const raw_heading = connector->connector_frame_heading();
    if (connector->used_support_node_count < (styled ? 2 : 4)) {
        return;
    }
    auto const heading = static_cast<float>(raw_heading);
    auto const first_index = styled ? 0 : 2;
    auto* const first_rail_node = connector->support_node(first_index, true);
    auto* const second_rail_node = connector->support_node(first_index + 1, true);
    auto const first = node_position(first_rail_node);
    auto const second = node_position(second_rail_node);
    auto const brace_size = static_cast<float>(distance + 0.1524f);
    auto const brace_half = brace_size * 0.5f;
    auto const reach = static_cast<float>(distance * 0.5 + FOUR_D_NINETY_REACH_BASE + static_cast<double>(brace_half) + 0.1f);
    engine::Vector3<float> const delta = {.x = second.x - first.x, .y = second.y - first.y, .z = second.z - first.z};
    auto const direction = engine::normalized(delta);
    auto const footer_type = second_variant == 1 ? FooterType::steel_round : FooterType::steel_box;
    auto const outer_shift_x = direction.x * reach;
    auto const outer_shift_y = direction.y * reach;
    auto const outer_shift_z = direction.z * reach;
    engine::Vector3<float> const outer = {.x = first.x + outer_shift_x, .y = first.y + outer_shift_y, .z = first.z + outer_shift_z};
    auto* const outer_free_node = supports->add_generated_free_node(prefab_index, &outer);
    auto const flags = beam_flags;
    add_sized_beam(prefab_index, first_rail_node, outer_free_node, BeamType::pipe, flags, size, size, 0);
    auto const inner_shift_x = direction.x * static_cast<float>(FOUR_D_NINETY_REACH_BASE);
    auto const inner_shift_y = direction.y * static_cast<float>(FOUR_D_NINETY_REACH_BASE);
    auto const inner_shift_z = direction.z * static_cast<float>(FOUR_D_NINETY_REACH_BASE);
    auto const raise = static_cast<float>(distance * 0.5 + FOUR_D_HEIGHT_OFFSET);
    engine::Vector3<float> const inner = {.x = (first.x + inner_shift_x) + 0.0f, .y = (first.y + inner_shift_y) + raise, .z = (first.z + inner_shift_z) + 0.0f};
    auto* const inner_free_node = supports->add_generated_free_node(prefab_index, &inner);
    auto* const first_footer = supports->add_generated_footer_node(prefab_index, &inner, footer_type, FooterConnectionStyle::extended_b, color,
                                                                    &flags, heading, FOOTER_HEIGHT_OFFSET);
    auto const marked_flags = flags | SupportFlag::absolute_roll;
    auto* const first_beam = add_sized_beam(prefab_index, inner_free_node, first_footer, BeamType::pipe, marked_flags,
                                            brace_size, brace_size, 0);
    auto const blend = height_above_terrain_blend(inner, terrain, engine::radians(25.0f), FOUR_D_BLEND_SCALE);
    auto const blend_x = direction.x * blend;
    auto const blend_y = direction.y * blend;
    auto const blend_z = direction.z * blend;
    engine::Vector3<float> const lowered = {.x = blend_x + inner.x, .y = blend_y + inner.y, .z = blend_z + inner.z};
    auto* const second_footer = supports->add_generated_footer_node(prefab_index, &lowered, footer_type, FooterConnectionStyle::extended_b,
                                                                     color, &flags, heading, FOOTER_HEIGHT_OFFSET);
    auto* const second_beam = add_sized_beam(prefab_index, outer_free_node, second_footer, BeamType::pipe, marked_flags,
                                             size, size, 0);
    supports->add_generated_beam_nodes(prefab_index, first_beam, false, false, 2.0f, 2.0f, 12.0f);
    supports->add_generated_beam_nodes(prefab_index, second_beam, false, false, 2.0f, 2.0f, 12.0f);
    auto const cross_brace_size =
        static_cast<float>(std::max(distance + FOUR_D_CROSS_BRACE_MARGIN, FOUR_D_NINETY_CROSS_BRACE_MINIMUM));
    supports->add_generated_cross_braces(prefab_index, first_beam, second_beam, static_cast<std::uint8_t>(placement_value), color,
                                         dims_tunnel, 12.0f, cross_brace_size, FOUR_D_CROSS_BRACE_ROLL, size);
}
}
