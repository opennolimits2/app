#include "nolimits/support_rail_connector.hpp"

#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/file_path.hpp"
#include "engine/linear_algebra.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/colorable_support_component.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/final_render_create_rasc_input.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/rail_connector_model.hpp"
#include "nolimits/rail_connector_path_models.hpp"
#include "nolimits/rail_connector_size_options.hpp"
#include "nolimits/section.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_rail_connector_shape.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_tools.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint32_t MAXIMUM_SUPPORT_NODES = 6;
}

engine::FilePath& SupportRailConnector::path() {
    return path_value;
}

engine::FilePath const& SupportRailConnector::path() const {
    return path_value;
}

SupportRailConnector::SupportRailConnector(PrefabNodeData const* data, std::uint32_t properties, std::uint32_t color, bool dims_tunnel)
    : path_value(data->path) {
    placement.tie_intersection_length = 0;
    placement.catwalk_intersection_length = 0;
    placement.brake_and_transport_intersection_length = 0;
    placement.reset();
    parameters = {};
    size = data->size;
    kind = static_cast<std::int32_t>(data->kind);
    set_properties(properties);
    color_index = static_cast<std::int32_t>(color);
    flags = with_flag(flags, SupportFlag::dims_tunnel, dims_tunnel);
    for (auto& node : support_nodes) {
        node.owner_rail_connector = this;
    }
    track_position = 0;
    refresh();
    set_size(size);
}

SupportRailConnector::~SupportRailConnector() {
    support_nodes[0].owner_rail_connector = nullptr;
    support_nodes[1].owner_rail_connector = nullptr;
    support_nodes[2].owner_rail_connector = nullptr;
    support_nodes[3].owner_rail_connector = nullptr;
    support_nodes[4].owner_rail_connector = nullptr;
    support_nodes[5].owner_rail_connector = nullptr;
}

SelectableSupportComponent const* SupportRailConnector::query_selectable_component() const {
    return this;
}

ColorableSupportComponent const* SupportRailConnector::query_colorable_component() const {
    return this;
}

SupportRailConnector const* SupportRailConnector::query_as_rail_connector() const {
    return this;
}

Support const* SupportRailConnector::as_support() const {
    return this;
}

void SupportRailConnector::refresh() {
    if (owner_point != nullptr) {
        auto* const base_track = owner_point->base_track;
        if (base_track != nullptr) {
            auto const* const coaster = base_track->coaster();
            if (coaster != nullptr) {
                engine::Matrix4x3rm<double> frame;
                double step_coord;
                owner_point->frame_and_step_coord(&frame, &step_coord);
                update_placement(coaster, &frame, base_track, &step_coord);
                return;
            }
        }
    }
    engine::Vector3<float> const origin = {};
    for (auto& node : support_nodes) {
        node.set_positions(&origin, &origin, false, true);
    }
    used_support_node_count = 0;
    placement.reset();
}

void SupportRailConnector::set_size(double new_size) {
    RailConnectorSizeOptions options;
    options.build_rail_connector_size_options(static_cast<std::uint32_t>(kind));
    auto const limited = options.maximum > new_size ? new_size : options.maximum;
    auto const clamped = options.minimum < new_size ? limited : options.minimum;
    if (size != clamped) {
        size = clamped;
        refresh();
    }
}

void SupportRailConnector::set_kind(std::uint32_t new_kind) {
    if (static_cast<std::uint32_t>(kind) == new_kind) {
        return;
    }
    kind = static_cast<std::int32_t>(new_kind);
    refresh();
    set_size(size);
}

void SupportRailConnector::set_owner_point(SupportTrackPoint* point) {
    owner_point = point;
    refresh();
}

SupportRailNode* SupportRailConnector::support_node(std::int32_t index, bool used_only) {
    if (used_only) {
        ASSERT(index >= 0 && used_support_node_count > index);
    } else {
        ASSERT(static_cast<std::uint32_t>(index) < MAXIMUM_SUPPORT_NODES);
    }
    return support_nodes.data() + static_cast<std::uint32_t>(index);
}

std::int32_t SupportRailConnector::support_node_index(SupportRailNode const* node, bool used_only) const {
    auto const count = used_only ? used_support_node_count : static_cast<std::int32_t>(MAXIMUM_SUPPORT_NODES);
    for (std::int32_t index = 0; index < count; ++index) {
        if (support_nodes.data() + index == node) {
            return index;
        }
    }
    return -1;
}

double SupportRailConnector::track_frame_heading(double pitch_limit) const {
    auto const& rows = placement.track_frame.rows;
    auto pitch = std::atan2(-rows[1][2], std::sqrt(rows[0][2] * rows[0][2] + rows[2][2] * rows[2][2]));
    if (std::fabs(pitch) > pitch_limit) {
        return std::atan2(rows[0][1], -rows[2][1]);
    }
    auto forward_x = -rows[0][2];
    auto forward_z = -rows[2][2];
    return std::atan2(forward_x, -forward_z);
}

engine::Matrix4x3rm<double> const* SupportRailConnector::placement_track_frame() const {
    return &placement.track_frame;
}

double SupportRailConnector::connector_frame_heading() const {
    auto const& rows = placement.connector_frame.rows;
    auto forward_x_squared = rows[0][2] * rows[0][2];
    auto forward_z_squared = rows[2][2] * rows[2][2];
    auto horizontal_length = std::sqrt(forward_x_squared + forward_z_squared);
    if (std::fabs(rows[1][2]) > horizontal_length) {
        return std::atan2(rows[0][1], -rows[2][1]);
    }
    auto forward_x = -rows[0][2];
    auto forward_z = -rows[2][2];
    return std::atan2(forward_x, -forward_z);
}

namespace {
constexpr std::uint32_t rail_connector_kind_base = 0x100;

constexpr std::uint32_t RAIL_CONNECTOR_KIND_COUNT = 0x10;

constexpr std::int32_t first_query_type = 0;

constexpr std::int32_t second_query_type = 2;

constexpr std::int32_t third_query_type = 3;

constexpr std::int32_t tube_spine_query_type = 6;

RailConnectorPlacementType placement_type_for_kind(std::int32_t kind, TrackStyle* style, Segment* segment, std::int32_t first_query, std::int32_t second_query) {
    auto const both = (first_query & second_query) == 1;
    switch (static_cast<std::uint32_t>(kind) - rail_connector_kind_base < RAIL_CONNECTOR_KIND_COUNT ? kind - 0x100 : -1) {
    case 0:
        return RailConnectorPlacementType::twisted_straight_down;
    case 1:
        return RailConnectorPlacementType::twisted_horizontal;
    case 2:
        return RailConnectorPlacementType::twisted_vertical;
    case 3:
        return RailConnectorPlacementType::corkscrew_straight_down;
    case 4:
        return both ? RailConnectorPlacementType::four_d_horizontal_b : RailConnectorPlacementType::four_d_horizontal_a;
    case 5:
        return both ? RailConnectorPlacementType::four_d_vertical_b : RailConnectorPlacementType::four_d_vertical_a;
    case 6:
        return both ? RailConnectorPlacementType::four_d_aligned_b : RailConnectorPlacementType::four_d_aligned_a;
    case 7:
        return both ? RailConnectorPlacementType::four_d_special_aligned_b : RailConnectorPlacementType::four_d_special_aligned_a;
    case 8:
        return RailConnectorPlacementType::suspended_horizontal;
    case 9:
        return RailConnectorPlacementType::suspended_vertical;
    case 0xf:
        return both ? RailConnectorPlacementType::four_d_special_horizontal_b : RailConnectorPlacementType::four_d_special_horizontal_a;
    case 0xa:
    case 0xb:
    case 0xc:
    case 0xd:
    case 0xe:
        return RailConnectorPlacementType::single_node;
    default:
        break;
    }
    if (kind == 1) {
        return RailConnectorPlacementType::unconnected;
    }
    if (kind == 2 && segment != nullptr) {
        double scale = 0;
        return style->spine_kind_and_scale(segment, &scale);
    }
    return RailConnectorPlacementType::single_node;
}

void place_single_node(SupportRailConnector& connector, engine::Matrix4x3rm<double> const& frame, engine::Vector3<double> const& point,
                       bool negate_direction = false) {
    connector.used_support_node_count = 1;
    auto const rail = frame.transform_point(point);
    auto const up = negate_direction ? engine::Vector3<double>{-frame.rows[0][1], -frame.rows[1][1], -frame.rows[2][1]} : up_direction(frame);
    connector.support_nodes[0].set_positions_from_doubles(&rail, &up, false, true);
    connector.placement.connector_frame = frame;
    connector.placement.track_frame = frame;
}

struct NodeLayout {
    std::array<engine::Vector3<float>, 6> points = {};
    std::array<bool, 6> ignores_rail_direction = {true, true, true, true, true, true};
    std::array<bool, 6> has_support_line = {true, true, true, true, true, true};
};

engine::Matrix4x3rm<double> frame_at_position(engine::Matrix4x3rm<double> const& frame, engine::Vector3<double> const& position) {
    auto const origin = frame.transform_point({position.x + 0.0, position.y + -0.25, position.z + 0.0});
    auto local = frame;
    local.rows[0][3] = origin.x;
    local.rows[1][3] = origin.y;
    local.rows[2][3] = origin.z;
    local.translate_locally(0.0, -0.25, 0.0);
    return local;
}

void place_layout_nodes(SupportRailConnector& connector, engine::Matrix4x3rm<double> const& local, std::int32_t count, NodeLayout const& layout,
                        engine::Vector3<float> const& axis, bool upper_skip, bool last_skip, bool double_connector) {
    auto const length = std::sqrt(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z);
    engine::Vector3<float> direction = {};
    if (!(length < 0x1p-22f)) {
        auto const inverse = 1.0f / length;
        direction = {axis.x * inverse, axis.y * inverse, axis.z * inverse};
    }
    connector.used_support_node_count = count;
    auto place = [&](std::size_t index) {
        connector.support_nodes[index].set_positions(&layout.points[index], &direction, layout.ignores_rail_direction[index], layout.has_support_line[index]);
    };
    place(0);
    place(1);
    if (!upper_skip) {
        place(2);
        place(3);
        if (!last_skip) {
            place(4);
            place(5);
        }
    }
    RecomputeShapeMatrixCaptures captures = {};
    engine::convert<float, double>(local, captures.matrix);
    captures.special_connector = upper_skip;
    captures.double_connector = double_connector;
    captures.tube_width = 0.5799999833106995f;
    captures.tube_height = 0.2199999988079071f;
    connector.placement.callback() = RecomputeShapeLambda<&recompute_shape_special_four_dimensional_connector, RecomputeShapeMatrixCaptures>{captures};
}

template <auto recompute_shape>
void place_two_rail_nodes(SupportRailConnector& connector, engine::Matrix4x3rm<double> const& frame, double first_y, double second_y, bool rotate) {
    connector.used_support_node_count = 2;
    auto const up = up_direction(frame);
    auto const first_rail = frame.transform_point({0.0, first_y, 0.0});
    connector.support_nodes[0].set_positions_from_doubles(&first_rail, &up, false, true);
    auto const second_rail = frame.transform_point({0.0, second_y, 0.0});
    connector.support_nodes[1].set_positions_from_doubles(&second_rail, &up, true, false);
    connector.placement.connector_frame = frame;
    if (rotate) {
        connector.placement.connector_frame.rotate_locally_around_z(3.141592653589793);
    }
    connector.placement.track_frame = frame;
    connector.placement.callback() = RecomputeShapeLambda<recompute_shape>{};
}

engine::Vector3<double> horizontal_direction(engine::Matrix4x3rm<double> const& frame) {
    auto const& rows = frame.rows;
    auto const partial = rows[0][2] * rows[0][2] + 0.0;
    auto const length = std::sqrt(rows[2][2] * rows[2][2] + partial);
    if (length < engine::negligible_magnitude<double>) {
        return {};
    }
    auto const inverse = 1.0 / length;
    return {-rows[0][2] * inverse, 0.0 * inverse, inverse * -rows[2][2]};
}

engine::Vector3<double> vertical_direction(engine::Matrix4x3rm<double> const& frame) {
    auto const& rows = frame.rows;
    auto const zero = 0.0;
    auto const length = std::sqrt(rows[1][2] * rows[1][2] + zero);
    if (length < engine::negligible_magnitude<double>) {
        return {};
    }
    auto const inverse = 1.0 / length;
    return {inverse * zero, inverse * -rows[1][2], inverse * zero};
}

engine::Matrix4x3rm<double> with_origin(engine::Matrix4x3rm<double> const& base, engine::Vector3<double> const& origin) {
    auto local = base;
    local.rows[0][3] = origin.x;
    local.rows[1][3] = origin.y;
    local.rows[2][3] = origin.z;
    return local;
}

void flip_toward_lower_side(engine::Matrix4x3rm<double>& local) {
    auto const forward = local.rotate_vector({1.0, 0.0, 0.0});
    auto const backward = local.rotate_vector({-1.0, 0.0, 0.0});
    if (!(forward.y >= backward.y)) {
        local.rotate_locally_around_y(3.141592653589793);
    }
}

engine::Vector3<float> normalized_axis(engine::Vector3<float> const& axis) {
    auto const length = std::sqrt(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z);
    if (length < 0x1p-22f) {
        return {};
    }
    auto const inverse = 1.0f / length;
    return {axis.x * inverse, axis.y * inverse, axis.z * inverse};
}

struct HorizontalRoll {
    double roll;
    float rotation;
};

HorizontalRoll horizontal_roll(double wrapped) {
    auto const half_turn = wrapped < 0.0 ? 0.0f : 3.1415927f;
    auto const out_of_range = wrapped < -1.5707963267948966 || wrapped > 1.5707963267948966;
    return {out_of_range ? -3.141592653589793 : 0.0,
            out_of_range ? static_cast<float>(static_cast<double>(half_turn) + -3.141592653589793) : half_turn};
}

struct DoubleNodeLayout {
    std::array<engine::Vector3<double>, 6> points = {};
    std::array<bool, 6> ignores_rail_direction = {true, true, true, true, true, true};
    std::array<bool, 6> has_support_line = {true, true, true, true, true, true};
};

engine::Matrix4x3rm<double> rail_end_frame(engine::Matrix4x3rm<double> const& frame, engine::Vector3<double> const& position, RollAngle const& roll) {
    auto const& rows = frame.rows;
    engine::Matrix4x3rm<double> base;
    auto const zero = 0.0;
    if (roll.vertical) {
        auto const length = std::sqrt(rows[1][2] * rows[1][2] + zero);
        engine::Vector3<double> direction = {};
        if (!(length < engine::negligible_magnitude<double>)) {
            auto const inverse = 1.0 / length;
            direction = {inverse * zero, inverse * -rows[1][2], inverse * zero};
        }
        vertical_frame_from_direction(direction, base, roll.angle);
    } else {
        auto const wrapped = engine::wrap_radians(roll.angle, true);
        horizontal_frame_from_direction(horizontal_direction(frame), base, wrapped < 0.0 ? -1.5707963267948966 : 1.5707963267948966);
    }
    auto const origin = frame.transform_point({position.x + 0.0, position.y + -0.25, position.z + 0.0});
    auto local = base;
    local.rows[0][3] = origin.x;
    local.rows[1][3] = origin.y;
    local.rows[2][3] = origin.z;
    local.translate_locally(0.0, -0.25, 0.0);
    if (roll.vertical) {
        local.rotate_locally_around_y(1.5707963267948966);
    }
    auto const forward = local.rotate_vector({1.0, 0.0, 0.0});
    auto const backward = local.rotate_vector({-1.0, 0.0, 0.0});
    if (!(forward.y >= backward.y)) {
        local.rotate_locally_around_y(3.141592653589793);
    }
    return local;
}

template <auto recompute_shape>
void place_double_rail_node_with_callback(SupportRailConnector& connector, engine::Matrix4x3rm<double> const& frame, double y) {
    auto const rail = frame.transform_point({0.0, y, 0.0});
    engine::Vector3<float> const secondary = {};
    connector.support_nodes[0].set_positions_from_double_rail(&rail, &secondary, false, true);
    connector.used_support_node_count = 1;
    connector.placement.connector_frame = frame;
    connector.placement.track_frame = frame;
    connector.placement.callback() = RecomputeShapeLambda<recompute_shape>{};
}

template <auto recompute_shape>
void place_single_node_with_callback(SupportRailConnector& connector, engine::Matrix4x3rm<double> const& frame, double y, bool negate_direction = false) {
    place_single_node(connector, frame, {0.0, y, 0.0}, negate_direction);
    connector.placement.callback() = RecomputeShapeLambda<recompute_shape>{};
}
}

void SupportRailConnector::place_frame_group(engine::Matrix4x3rm<double> const& frame, engine::Vector3<double> const& position, RailConnectorPlacementType type) {
    auto const upper_skip = type == RailConnectorPlacementType::four_d_special_aligned_a || type == RailConnectorPlacementType::four_d_special_aligned_b;
    auto const double_connector = type == RailConnectorPlacementType::four_d_aligned_b || type == RailConnectorPlacementType::four_d_special_aligned_b;
    auto const local = frame_at_position(frame, position);
    placement.connector_frame = local;
    placement.track_frame = frame;
    placement.position = position;
    NodeLayout layout;
    auto transformed = [&](double x, double y) { return engine::narrowed(local.transform_point({x, y, 0.0})); };
    if (upper_skip) {
        layout.points[0] = transformed(0.0, 0.0);
        layout.ignores_rail_direction[0] = false;
        layout.points[1] = transformed(0.0, -1.2999999523162842);
        layout.has_support_line[1] = false;
        place_layout_nodes(*this, local, 2, layout, layout.points[0] - layout.points[1], upper_skip, false, double_connector);
        return;
    }
    if (double_connector) {
        layout.points[0] = transformed(0.9572, -0.7599999904632568);
        layout.points[1] = transformed(-0.9572, -0.7599999904632568);
        layout.points[2] = transformed(0.4572, 0.0);
        layout.ignores_rail_direction[2] = false;
        layout.points[3] = transformed(0.4572, -1.2999999523162842);
        layout.points[4] = transformed(-0.4572, 0.0);
        layout.ignores_rail_direction[4] = false;
        layout.points[5] = transformed(-0.4572, -1.2999999523162842);
        place_layout_nodes(*this, local, 6, layout, layout.points[2] - layout.points[3], upper_skip, false, double_connector);
        return;
    }
    layout.points[0] = transformed(0.5, -0.7599999904632568);
    layout.points[1] = transformed(-0.5, -0.7599999904632568);
    layout.points[2] = transformed(0.0, 0.0);
    layout.ignores_rail_direction[2] = false;
    layout.points[3] = transformed(0.0, -1.2999999523162842);
    place_layout_nodes(*this, local, 4, layout, layout.points[2] - layout.points[3], upper_skip, true, double_connector);
}

void SupportRailConnector::place_pair_with_callback(engine::Matrix4x3rm<double> const& frame, RailConnectorPlacementType type) {
    auto const thick = type == RailConnectorPlacementType::pair_with_callback_b;
    auto const first = thick ? -0.9f : -0.75f;
    auto const second = first - 0.4f;
    auto const up = up_direction(frame);
    auto const first_rail = frame.transform_point({0.0, static_cast<double>(first), 0.0});
    support_nodes[0].set_positions_from_doubles(&first_rail, &up, false, true);
    auto const second_rail = frame.transform_point({0.0, static_cast<double>(second), 0.0});
    support_nodes[1].set_positions_from_doubles(&second_rail, &up, true, false);
    used_support_node_count = 2;
    placement.connector_frame = frame;
    placement.track_frame = frame;
    placement.callback() = RecomputeShapeLambda<&recompute_shape_vekoma_mk1100_flange_connector, RecomputeShapeFloatAndFlag>{{first, thick}};
}

void SupportRailConnector::place_horizontal_frame_node(engine::Matrix4x3rm<double> const& frame, engine::Vector3<double> const& position, RailConnectorPlacementType type,
                                                       bool tube_spine) {
    used_support_node_count = 1;
    auto const& rows = frame.rows;
    auto const partial = rows[0][2] * rows[0][2] + 0.0;
    auto const length = std::sqrt(rows[2][2] * rows[2][2] + partial);
    engine::Vector3<double> direction = {};
    if (!(length < engine::negligible_magnitude<double>)) {
        auto const inverse = 1.0 / length;
        direction = {-rows[0][2] * inverse, 0.0 * inverse, inverse * -rows[2][2]};
    }
    auto const roll = rows[1][1] < 0.0 ? 3.141592653589793 : 0.0;
    engine::Matrix4x3rm<double> local;
    horizontal_frame_from_direction(direction, local, roll);
    auto const inverted = placement.inverted;
    auto const offset = inverted ? 0.25 : -0.25;
    auto const origin = frame.transform_point({position.x + 0.0, offset + position.y, position.z + 0.0});
    local.rows[0][3] = origin.x;
    local.rows[1][3] = origin.y;
    local.rows[2][3] = origin.z;
    local.translate_locally(0.0, offset, 0.0);
    if (inverted) {
        local.rotate_locally_around_z(3.141592653589793);
    }
    placement.connector_frame = local;
    placement.track_frame = frame;
    placement.position = position;
    auto const twisted = type == RailConnectorPlacementType::twisted_straight_down;
    auto const clamp_offset = inverted ? 0.02 : -0.02;
    engine::Vector3<double> const rail = {local.rows[0][3], twisted ? local.rows[1][3] + clamp_offset : local.rows[1][3], local.rows[2][3]};
    engine::Vector3<float> const secondary = {0.0f, -1.0f, 0.0f};
    support_nodes[0].set_positions_from_double_rail(&rail, &secondary, false, true);
    if (twisted) {
        RecomputeShapeClampMatrix captures = {};
        engine::convert<float, double>(local, captures.matrix);
        captures.band_m_style = placement.band_m_style;
        captures.tube_spine = tube_spine;
        placement.callback() = RecomputeShapeLambda<&recompute_shape_horizontal_clamp, RecomputeShapeClampMatrix>{captures};
        return;
    }
    RecomputeShapeValuesAndMatrix captures = {};
    engine::convert<float, double>(local, captures.matrix);
    captures.tube_width = 0.20000000298023224f;
    captures.tube_length = 0.5f;
    captures.tube_height = 0.04f;
    placement.callback() = RecomputeShapeLambda<&recompute_shape_sized_tube, RecomputeShapeValuesAndMatrix>{captures};
}

void SupportRailConnector::place_crossbar_group(engine::Matrix4x3rm<double> const& frame, engine::Vector3<double> const& position, bool second_type,
                                                bool tube_spine) {
    auto const roll = roll_angle(frame, VerticalTolerance::degrees_45);
    auto const inverted = placement.inverted;
    auto const third = placement.band_m_dive_style;
    auto offset = inverted ? 0.5 : -0.5;
    engine::Matrix4x3rm<double> base;
    if (roll.vertical) {
        vertical_frame_from_direction(vertical_direction(frame), base, roll.angle);
    } else if (second_type) {
        auto const wrapped = engine::wrap_radians(roll.angle, true);
        horizontal_frame_from_direction(horizontal_direction(frame), base, wrapped < 0.0 ? -1.5707963267948966 : 1.5707963267948966);
    } else {
        auto const wrapped = engine::wrap_radians(roll.angle, true);
        horizontal_frame_from_direction(horizontal_direction(frame), base,
                                        (wrapped > 1.5707963267948966 || wrapped < -1.5707963267948966) ? -3.141592653589793 : 0.0);
    }
    offset *= 0.5;
    auto local = with_origin(base, frame.transform_point({position.x + 0.0, offset + position.y, position.z + 0.0}));
    local.translate_locally(0.0, offset, 0.0);
    if (second_type) {
        if (roll.vertical) {
            local.rotate_locally_around_y(1.5707963267948966);
        }
        if (inverted) {
            local.rotate_locally_around_z(3.141592653589793);
        }
        flip_toward_lower_side(local);
        placement.connector_frame = local;
        placement.connector_frame.rotate_locally_around_z(-1.5707963267948966);
        placement.track_frame = frame;
        placement.position = position;
        auto const size = this->size;
        auto const lower = -size;
        auto const spacing = third ? 0.42 : 0.25;
        used_support_node_count = 2;
        engine::Vector3<double> const secondary = {0.0, 1.0, 0.0};
        auto const first_rail = local.transform_point({-spacing, lower, 0.0});
        support_nodes[0].set_positions_from_doubles(&first_rail, &secondary, false, true);
        auto const second_rail = local.transform_point({spacing, lower, 0.0});
        support_nodes[1].set_positions_from_doubles(&second_rail, &secondary, false, true);
        auto const second_height = support_nodes[1].position(nullptr).y;
        auto const first_height = support_nodes[0].position(nullptr).y;
        if (second_height > first_height) {
            auto const first_position = support_nodes[0].position(nullptr);
            auto const second_position = support_nodes[1].position(nullptr);
            support_nodes[0].set_positions_from_double_secondary(&second_position, &secondary, false, true);
            support_nodes[1].set_positions_from_double_secondary(&first_position, &secondary, false, true);
        }
        RecomputeShapeSizeFlagMatrix captures = {};
        engine::convert<float, double>(local, captures.matrix);
        captures.size = size;
        captures.dive_style = third;
        captures.band_m_style = placement.band_m_style;
        captures.tube_spine = tube_spine;
        placement.callback() = RecomputeShapeLambda<&recompute_shape_dive_vertical_clamp, RecomputeShapeSizeFlagMatrix>{captures};
        return;
    }
    if (inverted) {
        local.rotate_locally_around_z(3.141592653589793);
    }
    placement.connector_frame = local;
    placement.connector_frame.rotate_locally_around_y(3.141592653589793);
    placement.connector_frame.rotate_locally_around_x(3.141592653589793);
    placement.track_frame = frame;
    placement.position = position;
    auto const size = this->size;
    auto const outer = third ? 1.0 : 2.0;
    auto const lower = -size;
    auto const inner = third ? 0.42 : 0.25;
    auto const first_rail = local.transform_point({outer, lower, 0.0});
    auto const second_rail = local.transform_point({inner, lower, 0.0});
    auto const third_rail = local.transform_point({-inner, lower, 0.0});
    auto const fourth_rail = local.transform_point({-outer, lower, 0.0});
    auto const x = first_rail.x - fourth_rail.x;
    auto const y = first_rail.y - fourth_rail.y;
    auto const z = first_rail.z - fourth_rail.z;
    auto const length = std::sqrt(z * z + (x * x + y * y));
    engine::Vector3<double> direction = {};
    if (!(length < engine::negligible_magnitude<double>)) {
        auto const inverse = 1.0 / length;
        direction = {x * inverse, y * inverse, z * inverse};
    }
    used_support_node_count = 4;
    support_nodes[0].set_positions_from_doubles(inverted ? &first_rail : &fourth_rail, &direction, true, true);
    support_nodes[1].set_positions_from_doubles(inverted ? &second_rail : &third_rail, &direction, false, true);
    support_nodes[2].set_positions_from_doubles(inverted ? &third_rail : &second_rail, &direction, false, true);
    support_nodes[3].set_positions_from_doubles(inverted ? &fourth_rail : &first_rail, &direction, true, true);
    RecomputeShapeSizeFlagMatrix captures = {};
    engine::convert<float, double>(local, captures.matrix);
    captures.size = size;
    captures.dive_style = third;
    captures.band_m_style = placement.band_m_style;
    captures.tube_spine = tube_spine;
    placement.callback() = RecomputeShapeLambda<&recompute_shape_dive_horizontal_clamp, RecomputeShapeSizeFlagMatrix>{captures};
}

void SupportRailConnector::place_triple_group(engine::Matrix4x3rm<double> const& frame, engine::Vector3<double> const& position) {
    auto const roll = roll_angle(frame, VerticalTolerance::degrees_45);
    engine::Matrix4x3rm<double> base;
    float rotation = 0;
    if (roll.vertical) {
        vertical_frame_from_direction(vertical_direction(frame), base, roll.angle);
    } else {
        auto const horizontal = horizontal_roll(engine::wrap_radians(roll.angle, true));
        rotation = horizontal.rotation;
        horizontal_frame_from_direction(horizontal_direction(frame), base, horizontal.roll);
    }
    auto local = with_origin(base, frame.transform_point({position.x + 0.0, position.y + 0.0, position.z + 0.0}));
    local.translate_locally(0.0, 0.0, 0.0);
    if (!roll.vertical) {
        local.rotate_locally_around_y(static_cast<double>(rotation));
    }
    placement.connector_frame = local;
    placement.track_frame = frame;
    placement.position = position;
    auto transformed = [&](double x, double y) { return engine::narrowed(local.transform_point({x, y, 0.0})); };
    std::array<engine::Vector3<float>, 3> const points = {transformed(0.35, 0.30000001192092896), transformed(0.0, 0.30000001192092896),
                                                         transformed(-0.35, 0.30000001192092896)};
    engine::Vector3<float> const direction = {0.0f, 1.0f, 0.0f};
    used_support_node_count = 3;
    support_nodes[0].set_positions(&points[0], &direction, true, true);
    support_nodes[1].set_positions(&points[1], &direction, false, true);
    support_nodes[2].set_positions(&points[2], &direction, true, true);
    RecomputeShapeMatrix captures = {};
    engine::convert<float, double>(local, captures.matrix);
    placement.callback() = RecomputeShapeLambda<&recompute_shape_suspended_horizontal, RecomputeShapeMatrix>{captures};
}

void SupportRailConnector::place_double_frame_group(engine::Matrix4x3rm<double> const& frame, engine::Vector3<double> const& position, RailConnectorPlacementType type) {
    auto const roll = roll_angle(frame, VerticalTolerance::degrees_45);
    engine::Matrix4x3rm<double> base;
    float rotation = 0;
    if (roll.vertical) {
        vertical_frame_from_direction(vertical_direction(frame), base, roll.angle);
    } else {
        auto const horizontal = horizontal_roll(engine::wrap_radians(roll.angle, true));
        rotation = horizontal.rotation;
        horizontal_frame_from_direction(horizontal_direction(frame), base, horizontal.roll);
    }
    auto local = with_origin(base, frame.transform_point({position.x + 0.0, position.y + -0.25, position.z + 0.0}));
    local.translate_locally(0.0, -0.25, 0.0);
    if (!roll.vertical) {
        local.rotate_locally_around_y(static_cast<double>(rotation));
    }
    auto const upper_skip = type == RailConnectorPlacementType::four_d_special_horizontal_a || type == RailConnectorPlacementType::four_d_special_horizontal_b;
    auto const double_connector = type == RailConnectorPlacementType::four_d_horizontal_b || type == RailConnectorPlacementType::four_d_special_horizontal_b;
    placement.connector_frame = local;
    placement.track_frame = frame;
    placement.position = position;
    DoubleNodeLayout layout;
    auto transformed = [&](double x, double y) { return local.transform_point({x, y, 0.0}); };
    std::int32_t count = 2;
    bool last_skip = false;
    engine::Vector3<double> first_axis;
    engine::Vector3<double> second_axis;
    if (upper_skip) {
        layout.points[0] = transformed(0.0, 0.0);
        layout.ignores_rail_direction[0] = false;
        layout.points[1] = transformed(0.0, -1.2999999523162842);
        layout.has_support_line[1] = false;
        first_axis = layout.points[0];
        second_axis = layout.points[1];
    } else if (double_connector) {
        layout.points[0] = transformed(0.9572, -0.7599999904632568);
        layout.points[1] = transformed(-0.9572, -0.7599999904632568);
        layout.points[2] = transformed(0.4572, 0.0);
        layout.ignores_rail_direction[2] = false;
        layout.points[3] = transformed(0.4572, -1.2999999523162842);
        layout.points[4] = transformed(-0.4572, 0.0);
        layout.ignores_rail_direction[4] = false;
        layout.points[5] = transformed(-0.4572, -1.2999999523162842);
        count = 6;
        first_axis = layout.points[2];
        second_axis = layout.points[3];
    } else {
        layout.points[0] = transformed(0.5, -0.7599999904632568);
        layout.points[1] = transformed(-0.5, -0.7599999904632568);
        layout.points[2] = transformed(0.0, 0.0);
        layout.ignores_rail_direction[2] = false;
        layout.points[3] = transformed(0.0, -1.2999999523162842);
        count = 4;
        last_skip = true;
        first_axis = layout.points[2];
        second_axis = layout.points[3];
    }
    auto const x = first_axis.x - second_axis.x;
    auto const y = first_axis.y - second_axis.y;
    auto const z = first_axis.z - second_axis.z;
    engine::Vector3<double> direction = {};
    auto const axis_length = std::sqrt(z * z + (x * x + y * y));
    if (!(axis_length < engine::negligible_magnitude<double>)) {
        auto const inverse = 1.0 / axis_length;
        direction = {x * inverse, y * inverse, z * inverse};
    }
    used_support_node_count = count;
    auto place = [&](std::size_t index) {
        support_nodes[index].set_positions_from_doubles(&layout.points[index], &direction, layout.ignores_rail_direction[index],
                                                                  layout.has_support_line[index]);
    };
    place(0);
    place(1);
    if (!upper_skip) {
        place(2);
        place(3);
        if (!last_skip) {
            place(4);
            place(5);
        }
    }
    RecomputeShapeMatrixCaptures captures = {};
    engine::convert<float, double>(local, captures.matrix);
    captures.special_connector = upper_skip;
    captures.double_connector = double_connector;
    captures.tube_width = 0.5799999833106995f;
    captures.tube_height = 0.2199999988079071f;
    captures.trailing_flag = false;
    placement.callback() = RecomputeShapeLambda<&recompute_shape_four_dimensional_connector_with_values, RecomputeShapeMatrixCaptures>{captures};
}

void SupportRailConnector::place_pair_group(engine::Matrix4x3rm<double> const& frame, engine::Vector3<double> const& position) {
    auto const roll = roll_angle(frame, VerticalTolerance::degrees_45);
    engine::Matrix4x3rm<double> base;
    if (roll.vertical) {
        vertical_frame_from_direction(vertical_direction(frame), base, roll.angle);
    } else {
        auto const wrapped = engine::wrap_radians(roll.angle, true);
        horizontal_frame_from_direction(horizontal_direction(frame), base, wrapped < 0.0 ? -1.5707963267948966 : 1.5707963267948966);
    }
    auto local = with_origin(base, frame.transform_point({position.x + 0.0, position.y + 0.0, position.z + 0.0}));
    local.translate_locally(0.0, 0.0, 0.0);
    if (roll.vertical) {
        local.rotate_locally_around_y(1.5707963267948966);
    }
    flip_toward_lower_side(local);
    placement.connector_frame = local;
    placement.track_frame = frame;
    placement.position = position;
    auto const first = engine::narrowed(local.transform_point({0.0, 0.30000001192092896, 0.0}));
    auto const second = engine::narrowed(local.transform_point({0.0, 1.0, 0.0}));
    auto const direction = normalized_axis(second - first);
    used_support_node_count = 2;
    support_nodes[0].set_positions(&first, &direction, false, true);
    support_nodes[1].set_positions(&second, &direction, true, true);
    RecomputeShapeMatrix captures = {};
    engine::convert<float, double>(local, captures.matrix);
    placement.callback() = RecomputeShapeLambda<&recompute_shape_suspended_horizontal_second, RecomputeShapeMatrix>{captures};
}

void SupportRailConnector::place_rail_end_group(engine::Matrix4x3rm<double> const& frame, engine::Vector3<double> const& position, RailConnectorPlacementType type) {
    auto const local = rail_end_frame(frame, position, roll_angle(frame, VerticalTolerance::degrees_45));
    placement.connector_frame = local;
    placement.track_frame = frame;
    placement.position = position;
    auto const six = type == RailConnectorPlacementType::four_d_vertical_b;
    NodeLayout layout;
    auto transformed = [&](double x, double y) { return engine::narrowed(local.transform_point({x, y, 0.0})); };
    if (six) {
        layout.points[0] = transformed(0.9572, -0.7599999904632568);
        layout.points[1] = transformed(-0.9572, -0.7599999904632568);
        layout.points[2] = transformed(0.4572, 0.0);
        layout.ignores_rail_direction[2] = false;
        layout.points[3] = transformed(0.4572, -1.2999999523162842);
        layout.points[4] = transformed(-0.4572, 0.0);
        layout.ignores_rail_direction[4] = false;
        layout.points[5] = transformed(-0.4572, -1.2999999523162842);
    } else {
        layout.points[0] = transformed(0.5, -0.7599999904632568);
        layout.points[1] = transformed(-0.5, -0.7599999904632568);
        layout.points[2] = transformed(0.0, 0.0);
        layout.ignores_rail_direction[2] = false;
        layout.points[3] = transformed(0.0, -1.2999999523162842);
    }
    auto const axis = layout.points[0] - layout.points[1];
    auto const length = std::sqrt(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z);
    engine::Vector3<float> direction = {};
    if (!(length < 0x1p-22f)) {
        auto const inverse = 1.0f / length;
        direction = {axis.x * inverse, axis.y * inverse, axis.z * inverse};
    }
    used_support_node_count = six ? 6 : 4;
    for (std::size_t index = 0; index < (six ? 6u : 4u); ++index) {
        support_nodes[index].set_positions(&layout.points[index], &direction, layout.ignores_rail_direction[index], true);
    }
    RecomputeShapeFlagAndMatrix captures = {};
    engine::convert<float, double>(local, captures.matrix);
    captures.double_connector = six;
    placement.callback() = RecomputeShapeLambda<&recompute_shape_double_or_single_four_dimensional_connector, RecomputeShapeFlagAndMatrix>{captures};
}

void SupportRailConnector::update_placement(NLCoaster const* coaster, engine::Matrix4x3rm<double> const* frame_pointer, BaseTrack* base_track,
                                              double const* step_coord) {
    auto const& frame = *frame_pointer;
    auto const track_index = coaster->index_of_base_track(base_track);
    auto* const style = coaster->style->track_style.get();
    engine::Vector3<double> position = {};
    auto* const segment = base_track->segmentation.segment_at(StepCoord{*step_coord});
    std::int32_t first_query = 0;
    std::int32_t second_query = 0;
    bool inverted = false;
    bool band_m_style = false;
    bool band_m_dive_style = false;
    bool tube_spine = false;
    if (segment != nullptr) {
        auto const start_distance = base_track->trace_distance(TrackTrace::center, segment->range.range_start);
        auto const end_distance = base_track->trace_distance(TrackTrace::center, segment->range.range_end);
        auto const track_length = base_track->trace_length(TrackTrace::center);
        auto const segment_length = track_distance_ahead(segment->range.range_over_end, segment->range.track.is_closed_circuit(), track_length,
                                                         start_distance, end_distance);
        auto const step_distance = base_track->trace_distance(TrackTrace::center, StepCoord{*step_coord});
        auto const closed_circuit = base_track->closed_circuit;
        auto const distance_into_segment =
            track_distance_ahead(step_distance < start_distance && closed_circuit, closed_circuit, track_length, start_distance, step_distance);
        auto const& segments = base_track->segmentation.segments;
        auto const index = base_track->segmentation.segment_index(segment);
        Segment const* previous_segment = nullptr;
        if (index >= 1) {
            previous_segment = segments[index - 1];
        } else if (closed_circuit) {
            previous_segment = segments.back();
        }
        Segment const* next_segment = nullptr;
        if (index + 1 < static_cast<std::int32_t>(segments.size())) {
            next_segment = segments[index + 1];
        } else if (closed_circuit) {
            next_segment = segments.front();
        }
        CenterOffsetRequest const request = {
            .segment = segment,
            .segment_length = segment_length,
            .distance_into_segment = distance_into_segment,
            .connector_kind = kind,
            .current_slot = style->mapped_slot(segment),
            .previous_slot = previous_segment != nullptr ? style->mapped_slot(previous_segment) : -1,
            .next_slot = next_segment != nullptr ? style->mapped_slot(next_segment) : -1,
        };
        position = style->center_offset_at(request);
        inverted = style->core.inverted;
        band_m_style = style->style_id >= TrackStyleId::band_m_sitdown && style->style_id <= TrackStyleId::band_m_wing;
        band_m_dive_style = style->style_id == TrackStyleId::band_m_dive;
        first_query = style->has_feature(first_query_type, nullptr);
        if (first_query != 0) {
            second_query = style->has_feature(second_query_type, segment);
        }
        style->has_feature(third_query_type, segment);
        tube_spine = style->has_feature(tube_spine_query_type, segment) != 0;
    }
    auto const type = placement_type_for_kind(kind, style, segment, first_query, second_query);
    placement.reset();
    placement.track_index = track_index;
    placement.step_coord = *step_coord;
    placement.inverted = inverted;
    placement.band_m_style = band_m_style;
    placement.band_m_dive_style = band_m_dive_style;
    placement.placement_type = type;
    auto const intersection_lengths = style->core.rasc_tie_intersection_length(type);
    placement.tie_intersection_length = intersection_lengths.x;
    placement.brake_and_transport_intersection_length = intersection_lengths.y;
    placement.catwalk_intersection_length = intersection_lengths.z;
    switch (type) {
    case RailConnectorPlacementType::none:
        used_support_node_count = 0;
        break;
    case RailConnectorPlacementType::unconnected:
        used_support_node_count = 0;
        placement.connector_frame = frame;
        placement.track_frame = frame;
        break;
    case RailConnectorPlacementType::gerstlauer_1200_two_tube:
        place_single_node_with_callback<&recompute_shape_gerstlauer_1200_two_tube>(*this, frame, -0.4);
        break;
    case RailConnectorPlacementType::gerstlauer_1200_three_tube:
        place_single_node_with_callback<&recompute_shape_gerstlauer_1200_three_tube>(*this, frame, -0.91);
        break;
    case RailConnectorPlacementType::gerstlauer_modern_two_tube_bevel:
        place_single_node_with_callback<&recompute_shape_gerstlauer_modern_two_tube_bevel>(*this, frame, -0.254);
        break;
    case RailConnectorPlacementType::gerstlauer_modern_three_tube_bevel:
        place_single_node_with_callback<&recompute_shape_gerstlauer_modern_three_tube_bevel>(*this, frame, -0.91);
        break;
    case RailConnectorPlacementType::gerstlauer_800_two_tube:
        place_single_node_with_callback<&recompute_shape_gerstlauer_800_two_tube>(*this, frame, -0.268);
        break;
    case RailConnectorPlacementType::gerstlauer_800_three_tube:
        place_single_node_with_callback<&recompute_shape_gerstlauer_800_three_tube>(*this, frame, -0.6097);
        break;
    case RailConnectorPlacementType::gerstlauer_ac_two_tube:
        place_single_node_with_callback<&recompute_shape_gerstlauer_ac_two_tube>(*this, frame, -0.21);
        break;
    case RailConnectorPlacementType::gerstlauer_ac_three_tube:
        place_single_node_with_callback<&recompute_shape_gerstlauer_ac_three_tube>(*this, frame, -0.94);
        break;
    case RailConnectorPlacementType::int_900_two_tube:
        place_single_node_with_callback<&recompute_shape_int_900_two_tube>(*this, frame, -0.17);
        break;
    case RailConnectorPlacementType::schwarz_900_two_tube:
        place_single_node_with_callback<&recompute_shape_schwarz_900_two_tube>(*this, frame, -0.29);
        break;
    case RailConnectorPlacementType::maurer_spinning_rasc:
        place_single_node_with_callback<&recompute_shape_maurer_spinning_rasc>(*this, frame, -0.25);
        break;
    case RailConnectorPlacementType::zamperla_spinning_rasc:
        place_single_node_with_callback<&recompute_shape_zamperla_spinning_rasc>(*this, frame, -0.08);
        break;
    case RailConnectorPlacementType::zamperla_junior_two_pipe_support:
        place_single_node_with_callback<&recompute_shape_zamperla_junior_two_pipe_support>(*this, frame, -0.14);
        break;
    case RailConnectorPlacementType::motogp_rail_connector:
        place_single_node_with_callback<&recompute_shape_motogp_rail_connector>(*this, frame, -0.18);
        break;
    case RailConnectorPlacementType::zamperla_two_tube_tie:
        place_single_node_with_callback<&recompute_shape_zamperla_two_tube_tie>(*this, frame, -0.19);
        break;
    case RailConnectorPlacementType::flanged_tube_connector:
        place_single_node_with_callback<&recompute_shape_flanged_tube_connector>(*this, frame, -0.800000011920929);
        break;
    case RailConnectorPlacementType::xtrain_two_pipe_connector:
        place_single_node_with_callback<&recompute_shape_xtrain_two_pipe_connector>(*this, frame, -0.35);
        break;
    case RailConnectorPlacementType::junior_rail_connector:
        place_single_node_with_callback<&recompute_shape_junior_rail_connector>(*this, frame, -0.3);
        break;
    case RailConnectorPlacementType::four_tube_flanged_connector:
        place_single_node_with_callback<&recompute_shape_four_tube_flanged_connector>(*this, frame, -1.02);
        break;
    case RailConnectorPlacementType::bts_spike_dragster_flanged_connector:
        place_single_node_with_callback<&recompute_shape_bts_spike_dragster_flanged_connector>(*this, frame, -0.9);
        break;
    case RailConnectorPlacementType::zierer_tc1200_two_tube:
        place_single_node_with_callback<&recompute_shape_zierer_tc1200_two_tube>(*this, frame, -0.2);
        break;
    case RailConnectorPlacementType::zierer_tc1200_three_tube_connector:
        place_single_node_with_callback<&recompute_shape_zierer_tc1200_three_tube_connector>(*this, frame, -1.2);
        break;
    case RailConnectorPlacementType::zierer_fc700_two_tube:
        place_single_node_with_callback<&recompute_shape_zierer_fc700_two_tube>(*this, frame, -0.2);
        break;
    case RailConnectorPlacementType::zierer_esc900_two_tube:
        place_single_node_with_callback<&recompute_shape_zierer_esc900_two_tube>(*this, frame, -0.17);
        break;
    case RailConnectorPlacementType::zierer_tube_box_connector:
        place_single_node_with_callback<&recompute_shape_zierer_tube_box_connector>(*this, frame, -1.0);
        break;
    case RailConnectorPlacementType::vekoma_minetrain_cbeam_connector:
        place_double_rail_node_with_callback<&recompute_shape_vekoma_minetrain_cbeam_connector>(*this, frame, -1.0499999523162842);
        break;
    case RailConnectorPlacementType::vekoma_mk1100_cbeam_connector:
        place_double_rail_node_with_callback<&recompute_shape_vekoma_mk1100_cbeam_connector>(*this, frame, -1.2000000476837158);
        break;
    case RailConnectorPlacementType::four_d_horizontal_a:
    case RailConnectorPlacementType::four_d_horizontal_b:
    case RailConnectorPlacementType::four_d_special_horizontal_a:
    case RailConnectorPlacementType::four_d_special_horizontal_b:
        place_double_frame_group(frame, position, type);
        break;
    case RailConnectorPlacementType::suspended_horizontal:
        place_triple_group(frame, position);
        break;
    case RailConnectorPlacementType::suspended_vertical:
        place_pair_group(frame, position);
        break;
    case RailConnectorPlacementType::twisted_horizontal:
    case RailConnectorPlacementType::twisted_vertical:
        place_crossbar_group(frame, position, type == RailConnectorPlacementType::twisted_vertical, tube_spine);
        break;
    case RailConnectorPlacementType::four_d_vertical_a:
    case RailConnectorPlacementType::four_d_vertical_b:
        place_rail_end_group(frame, position, type);
        break;
    case RailConnectorPlacementType::corkscrew_straight_down:
    case RailConnectorPlacementType::twisted_straight_down:
        place_horizontal_frame_node(frame, position, type, tube_spine);
        break;
    case RailConnectorPlacementType::gerstlauer_iic_two_tube:
        place_single_node_with_callback<&recompute_shape_gerstlauer_iic_two_tube>(*this, frame, 0.3333332, true);
        break;
    case RailConnectorPlacementType::gerstlauer_iic_three_tube:
        place_single_node_with_callback<&recompute_shape_gerstlauer_iic_three_tube>(*this, frame, 0.94, true);
        break;
    case RailConnectorPlacementType::int_900_two_tube_second:
        place_single_node(*this, frame, {0.0, 0.17, 0.0});
        placement.connector_frame.rotate_locally_around_z(3.141592653589793);
        placement.callback() = RecomputeShapeLambda<&recompute_shape_int_900_two_tube_second>{};
        break;
    case RailConnectorPlacementType::ironhorse_tie_connector: {
        used_support_node_count = 1;
        auto const rail = frame.transform_point({0.0, -0.08, 0.0});
        auto const up = up_direction(frame);
        support_nodes[0].set_positions_from_doubles(&rail, &up, false, true);
        std::array<engine::Matrix4x3rm<double>, 5> outputs;
        base_track->rail_segment_frames(step_coord, &placement.track_frame, &outputs[0], &outputs[1], &outputs[2], &outputs[3], &outputs[4]);
        auto const heading = static_cast<float>(track_frame_heading(0x1.8da7e39bae2a3p0));
        auto const rotation = static_cast<float>(std::atan2(placement.track_frame.rows[1][0], placement.track_frame.rows[1][1]));
        auto& connector_frame = placement.connector_frame;
        connector_frame.set_rotation_around_y(static_cast<double>(-heading));
        connector_frame.rotate_locally_around_z(static_cast<double>(rotation));
        connector_frame.rows[0][3] = placement.track_frame.rows[0][3];
        connector_frame.rows[1][3] = placement.track_frame.rows[1][3];
        connector_frame.rows[2][3] = placement.track_frame.rows[2][3];
        RecomputeShapeFourMatrices captures = {};
        engine::convert<float, double>(outputs[1], captures.matrices[0]);
        engine::convert<float, double>(outputs[3], captures.matrices[1]);
        engine::convert<float, double>(outputs[2], captures.matrices[2]);
        engine::convert<float, double>(outputs[4], captures.matrices[3]);
        placement.callback() = RecomputeShapeLambda<&recompute_shape_ironhorse_tie_connector, RecomputeShapeFourMatrices>{captures};
        break;
    }
    case RailConnectorPlacementType::bts_spike_vertical_double_tube_connector: {
        used_support_node_count = 2;
        engine::Vector3<double> const side = {frame.rows[0][0], frame.rows[1][0], frame.rows[2][0]};
        engine::Vector3<double> const opposite = {-frame.rows[0][0], -frame.rows[1][0], -frame.rows[2][0]};
        auto const first_rail = frame.transform_point({-0.25, -1.0, 0.0});
        support_nodes[0].set_positions_from_doubles(&first_rail, &opposite, false, true);
        auto const second_rail = frame.transform_point({0.25, -1.0, 0.0});
        support_nodes[1].set_positions_from_doubles(&second_rail, &side, false, true);
        placement.connector_frame = frame;
        placement.connector_frame.translate_locally(0.0, 0.0, 0.0);
        placement.track_frame = frame;
        placement.callback() = RecomputeShapeLambda<&recompute_shape_bts_spike_vertical_double_tube_connector>{};
        break;
    }
    case RailConnectorPlacementType::int_900_three_tube_flanged:
        place_two_rail_nodes<&recompute_shape_int_900_three_tube_flanged_connector>(*this, frame, -0.9800000190734863, -1.2799999713897705, false);
        break;
    case RailConnectorPlacementType::int_900_three_tube_flanged_mirrored:
        place_two_rail_nodes<&recompute_shape_int_900_three_tube_flanged_connector>(*this, frame, 0.9800000190734863, 1.2799999713897705, true);
        break;
    case RailConnectorPlacementType::int_900_four_tube_flanged:
        place_two_rail_nodes<&recompute_shape_int_900_four_tube_flanged_connector>(*this, frame, -1.0800000429153442, -1.3799999952316284, false);
        break;
    case RailConnectorPlacementType::int_900_four_tube_flanged_mirrored:
        place_two_rail_nodes<&recompute_shape_int_900_four_tube_flanged_connector>(*this, frame, 1.0800000429153442, 1.3799999952316284, true);
        break;
    case RailConnectorPlacementType::mack_launch_tie_support_a:
    case RailConnectorPlacementType::mack_launch_tie_support_b:
        place_single_node_with_callback<&recompute_shape_mack_launch_tie_support>(*this, frame, -0.93);
        break;
    case RailConnectorPlacementType::mack_launch_two_tube_tie_support:
        place_single_node(*this, frame, {0.0, -0.22, 0.0}, false);
        placement.callback() = [](engine::JobState& job, FinalRenderCreateRascInput& input) {
            engine::FilePath path("base:data/coasterstyles/mack_launch/macklaunch_tie_support_2tube.lwo");
            build_rail_connector_model(&job, input.builder, input.target, input.table, &path, &input.track_frame, input.sky_light_factor,
                                       input.near_detail, input.unpainted_metal);
            auto* const builder = input.builder;
            builder->push_matrix();
            builder->multiply(input.track_frame);
            builder->add_box_beam(input.tie_material.get(), BoxBeamOption::chamfered, {.x = -0.5f, .y = 0.0f, .z = 0.0f}, {.x = 0.5f, .y = 0.0f, .z = 0.0f},
                                  0.08f, 0.08f, 0.0f, true, {.x = 0.0f, .y = 1.0f, .z = 0.0f}, true, {.x = -1.0f, .y = 0.0f, .z = 0.0f});
            builder->pop_matrix();
        };
        break;
    case RailConnectorPlacementType::four_d_aligned_a:
    case RailConnectorPlacementType::four_d_aligned_b:
    case RailConnectorPlacementType::four_d_special_aligned_a:
    case RailConnectorPlacementType::four_d_special_aligned_b:
        place_frame_group(frame, position, type);
        break;
    case RailConnectorPlacementType::pair_with_callback_a:
    case RailConnectorPlacementType::pair_with_callback_b:
        place_pair_with_callback(frame, type);
        break;
    case RailConnectorPlacementType::rollbob_tie_valley:
        place_single_node_with_callback<&recompute_shape_rollbob_tie_valley>(*this, frame, -0.148);
        break;
    case RailConnectorPlacementType::rollbob_tie_mountain:
        place_single_node_with_callback<&recompute_shape_rollbob_tie_mountain>(*this, frame, -0.198);
        break;
    default:
        if (static_cast<std::uint32_t>(type) > static_cast<std::uint32_t>(RailConnectorPlacementType::rollbob_tie_mountain) || type == RailConnectorPlacementType::single_node) {
            place_single_node(*this, frame, position);
        }
        break;
    }
    auto const used = used_support_node_count;
    if (used > 5) {
        return;
    }
    auto& first_node = support_nodes[0];
    for (std::int32_t index = used; index <= 5; ++index) {
        auto* const node = support_nodes.data() + index;
        if (used_support_node_count < 1) {
            engine::Vector3<float> const origin = {};
            node->set_positions(&origin, &origin, false, true);
            continue;
        }
        auto const rail = first_node.position(nullptr);
        node->set_positions(&rail, &first_node.secondary_position, false, true);
    }
}
}
