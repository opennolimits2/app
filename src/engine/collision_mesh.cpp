#include "engine/collision_mesh.hpp"

#include "engine/collision_box.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/standard_mesh.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace engine {

template <typename Node>
bool CollisionNodeSet<Node>::child_bounds_hit(AxisAlignedBoundingBox const& child, Matrix4x3rm<float> const* world, OrientedBoundingBox const* box,
                                              Vector3<float> const* direction, SceneQuery const* query) {
    if (world == nullptr) {
        return box->sweep_hits_axis_aligned(direction, &child, query->distance);
    }
    auto const transformed = child.transformed(*world);
    return box->sweep_hits_axis_aligned(direction, &transformed, query->distance);
}

template <typename Node>
bool CollisionNodeSet<Node>::visit_collision_leaf(CollisionNodeVisitor const* visitor, Matrix4x3rm<float> const* world, CollisionBox const* box,
                                                  std::uint32_t index, Vector3<float> const* direction, SceneQuery* query) const {
    auto mode = visitor->mode;
    if (!visitor->accepts_part(index, &mode, visitor->context)) {
        return false;
    }
    Triangle triangle;
    get_triangle(index, &triangle, context);
    if (world != nullptr) {
        for (auto& vertex : triangle.vertices) {
            Vector3<float> transformed;
            transform_point_matrix4x3rm_dispatched(*world, vertex, transformed);
            vertex = transformed;
        }
    }
    Vector3<float> const stationary;
    auto hit = false;
    for (auto const& box_triangle : box->triangles) {
        float time;
        if (!triangle.sweep_hits_triangle(&stationary, &box_triangle, direction, &time, query->distance)) {
            continue;
        }
        if (time < query->distance) {
            query->record_hit(index, time);
            hit = true;
        }
    }
    return hit;
}

AxisAlignedBoundingBox decode_child_bounds(AxisAlignedBoundingBox const& bounds, std::array<std::uint8_t, 3> const& quantized,
                                           CollisionNodeFlag flags, std::array<CollisionNodeFlag, 3> const& upper_bound_flags) {
    auto const centers = component_array(bounds.center);
    auto const halves = component_array(bounds.half_extents);
    std::array<float, 3> child_centers;
    std::array<float, 3> child_halves;
    for (std::size_t axis = 0; axis < 3; ++axis) {
        auto const upper_bound = has_flag(flags, upper_bound_flags[axis]);
        std::uint32_t const low = upper_bound ? 0 : quantized[axis];
        std::uint32_t const high = upper_bound ? quantized[axis] : 0xff;
        auto const base = centers[axis] - halves[axis];
        auto const half = static_cast<double>(halves[axis]);
        auto const minimum = static_cast<float>(static_cast<double>(low) / 127.5 * half + static_cast<double>(base));
        auto const child_half = static_cast<float>(static_cast<double>(static_cast<std::int32_t>(high - low)) / 255.0 * half);
        child_centers[axis] = minimum + child_half;
        child_halves[axis] = child_half;
    }
    return {.center = {.x = child_centers[0], .y = child_centers[1], .z = child_centers[2]},
            .half_extents = {.x = child_halves[0], .y = child_halves[1], .z = child_halves[2]}};
}

template <typename Node>
bool CollisionNodeSet<Node>::visit_collision_nodes(CollisionNodeVisitor const* visitor, AxisAlignedBoundingBox const* bounds, Matrix4x3rm<float> const* world,
                                                   std::uint32_t node_index, CollisionBox const* box, Vector3<float> const* direction,
                                                   SceneQuery* query) const {
    auto const& node = nodes[node_index];
    auto hit = false;
    if (has_flag(node.flags, CollisionNodeFlag::first_leaf)) {
        hit = visit_collision_leaf(visitor, world, box, node.first_child, direction, query);
    } else {
        auto const child = decode_child_bounds(*bounds, node.first_bounds, node.flags, collision_first_upper_bound_flags);
        if (child_bounds_hit(child, world, &box->box, direction, query)) {
            hit = visit_collision_nodes(visitor, &child, world, node.first_child, box, direction, query);
        }
    }
    if (has_flag(node.flags, CollisionNodeFlag::second_leaf)) {
        auto const second_hit = visit_collision_leaf(visitor, world, box, node.second_child, direction, query);
        return hit || second_hit;
    }
    if (node.second_child == 0) {
        return hit;
    }
    auto const child = decode_child_bounds(*bounds, node.second_bounds, node.flags, collision_second_upper_bound_flags);
    if (!child_bounds_hit(child, world, &box->box, direction, query)) {
        return hit;
    }
    auto const second_hit = visit_collision_nodes(visitor, &child, world, node.second_child, box, direction, query);
    return hit || second_hit;
}

template <typename Node>
bool CollisionNodeSet<Node>::aligned_child_bounds_hit(AxisAlignedBoundingBox const& child, Matrix4x3rm<float> const* world, AlignedSweep const* sweep,
                                                      SceneQuery const* query) {
    if (world == nullptr) {
        return sweep->box.sweep_hits_axis_aligned(&sweep->direction, &child, query->distance);
    }
    auto const transformed = child.transformed(*world);
    return sweep->box.sweep_hits_axis_aligned(&sweep->direction, &transformed, query->distance);
}

template <typename Node>
bool CollisionNodeSet<Node>::visit_aligned_collision_leaf(CollisionNodeVisitor const* visitor, Matrix4x3rm<float> const* world, std::uint32_t index,
                                                          AlignedSweep const* sweep, SceneQuery* query) const {
    auto mode = visitor->mode;
    if (!visitor->accepts_part(index, &mode, visitor->context)) {
        return false;
    }
    Triangle triangle;
    get_triangle(index, &triangle, context);
    auto time = 0.0f;
    Plane<float> plane;
    auto const overlaps_initially = sweep->reports_initial_overlap && triangle.overlaps_box(world, &sweep->box, &plane);
    if (!overlaps_initially && !triangle.sweep_hits_box(world, &sweep->box, &sweep->direction, &time, &plane)) {
        return false;
    }
    if (!(time < query->distance)) {
        return false;
    }
    query->record_hit(index, time);
    query->hit_plane = plane;
    return true;
}

template <typename Node>
bool CollisionNodeSet<Node>::visit_aligned_collision_nodes(CollisionNodeVisitor const* visitor, AxisAlignedBoundingBox const* bounds,
                                                           Matrix4x3rm<float> const* world, std::uint32_t node_index, AlignedSweep const* sweep,
                                                           SceneQuery* query) const {
    auto const& node = nodes[node_index];
    auto hit = false;
    if (has_flag(node.flags, CollisionNodeFlag::first_leaf)) {
        hit = visit_aligned_collision_leaf(visitor, world, node.first_child, sweep, query);
    } else {
        auto const child = decode_child_bounds(*bounds, node.first_bounds, node.flags, collision_first_upper_bound_flags);
        if (aligned_child_bounds_hit(child, world, sweep, query)) {
            hit = visit_aligned_collision_nodes(visitor, &child, world, node.first_child, sweep, query);
        }
    }
    if (has_flag(node.flags, CollisionNodeFlag::second_leaf)) {
        auto const second_hit = visit_aligned_collision_leaf(visitor, world, node.second_child, sweep, query);
        return hit || second_hit;
    }
    if (node.second_child == 0) {
        return hit;
    }
    auto const child = decode_child_bounds(*bounds, node.second_bounds, node.flags, collision_second_upper_bound_flags);
    if (!aligned_child_bounds_hit(child, world, sweep, query)) {
        return hit;
    }
    auto const second_hit = visit_aligned_collision_nodes(visitor, &child, world, node.second_child, sweep, query);
    return hit || second_hit;
}

bool CollisionTree::traverse(AcceptCollisionPart accepts_part, void* context, Matrix4x3rm<float> const* world, CollisionBox const* box,
                             Vector3<float> const* direction, SceneQuery* query) const {
    if (compact.nodes.empty() && wide.nodes.empty()) {
        return false;
    }
    CollisionNodeVisitor const visitor = {.accepts_part = accepts_part, .context = context, .mode = query->mode};
    if (!compact.nodes.empty()) {
        return compact.visit_collision_nodes(&visitor, &bounds, world, 0, box, direction, query);
    }
    return wide.visit_collision_nodes(&visitor, &bounds, world, 0, box, direction, query);
}

bool CollisionTree::traverse_aligned(AcceptCollisionPart accepts_part, void* context, Matrix4x3rm<float> const* world, AlignedSweep const* sweep,
                                     SceneQuery* query) const {
    CollisionNodeVisitor const visitor = {.accepts_part = accepts_part, .context = context, .mode = query->mode};
    if (!compact.nodes.empty()) {
        return compact.visit_aligned_collision_nodes(&visitor, &bounds, world, 0, sweep, query);
    }
    if (!wide.nodes.empty()) {
        return wide.visit_aligned_collision_nodes(&visitor, &bounds, world, 0, sweep, query);
    }
    return false;
}

namespace {
constexpr std::uint32_t COMPACT_TRIANGLE_LIMIT = 0xfffe;

constexpr float ONE_THIRD = 0.33333334f;

void extend_triangle_extent(Vector3<float> const& first, Vector3<float> const& second, Vector3<float> const& third, TriangleBoundsRecord& record) {
    record.minimum = first;
    record.maximum = first;
    extend_extent(second.x, record.minimum.x, record.maximum.x);
    extend_extent(second.y, record.minimum.y, record.maximum.y);
    extend_extent(second.z, record.minimum.z, record.maximum.z);
    extend_extent(third.x, record.minimum.x, record.maximum.x);
    extend_extent(third.y, record.minimum.y, record.maximum.y);
    extend_extent(third.z, record.minimum.z, record.maximum.z);
}
}

void CollisionTree::build(std::int32_t triangle_count, GetCollisionTriangle get_triangle, void* context) {
    clear();
    if (triangle_count == 0 || get_triangle == nullptr) {
        return;
    }
    auto const count = static_cast<std::uint32_t>(triangle_count);
    std::vector<TriangleBoundsRecord> records(count);
    for (std::uint32_t index = 0; index != count; ++index) {
        Triangle triangle;
        get_triangle(index, &triangle, context);
        auto const& vertices = triangle.vertices;
        auto& record = records[index];
        record.centroid.x = ((vertices[0].x + vertices[1].x) + vertices[2].x) * ONE_THIRD;
        record.centroid.y = ((vertices[0].y + vertices[1].y) + vertices[2].y) * ONE_THIRD;
        record.centroid.z = ((vertices[0].z + vertices[1].z) + vertices[2].z) * ONE_THIRD;
        extend_triangle_extent(vertices[0], vertices[1], vertices[2], record);
    }
    Vector3<float> minimum = records[0].minimum;
    Vector3<float> maximum = records[0].maximum;
    for (std::uint32_t index = 1; index < count; ++index) {
        auto const& record = records[index];
        if (record.minimum.x < minimum.x) {
            minimum.x = record.minimum.x;
        }
        if (record.maximum.x > maximum.x) {
            maximum.x = record.maximum.x;
        }
        if (record.minimum.y < minimum.y) {
            minimum.y = record.minimum.y;
        }
        if (record.maximum.y > maximum.y) {
            maximum.y = record.maximum.y;
        }
        if (record.minimum.z < minimum.z) {
            minimum.z = record.minimum.z;
        }
        if (record.maximum.z > maximum.z) {
            maximum.z = record.maximum.z;
        }
    }
    std::array<Vector3<float>, 2> const extent = {minimum, maximum};
    if (count > COMPACT_TRIANGLE_LIMIT) {
        wide.get_triangle = get_triangle;
        wide.context = context;
        build_wide_triangle_tree(count, extent.data(), records.data());
    } else {
        compact.get_triangle = get_triangle;
        compact.context = context;
        build_compact_triangle_tree(static_cast<std::uint16_t>(count), extent.data(), records.data());
    }
    bounds.set_from_minimum_and_maximum(extent[0], extent[1]);
}

void CollisionTree::clear() {
    bounds = {};
    compact = {};
    wide = {};
}

namespace {
struct MinimumMaximumBounds {
    Vector3<float> minimum;
    Vector3<float> maximum;
};

constexpr double QUANTIZATION_SCALE = 127.5;

constexpr double QUANTIZATION_DIVISOR = 255.0;

constexpr std::int32_t QUANTIZATION_MAXIMUM = 255;

float& component(Vector3<float>& vector, std::size_t axis) {
    if (axis == 0) {
        return vector.x;
    }
    if (axis == 1) {
        return vector.y;
    }
    return vector.z;
}

float component(Vector3<float> const& vector, std::size_t axis) {
    if (axis == 0) {
        return vector.x;
    }
    if (axis == 1) {
        return vector.y;
    }
    return vector.z;
}

std::int32_t convert_to_int32(double value) {
    if (std::isnan(value)) {
        return 0;
    }
    if (value >= 2147483648.0) {
        return std::numeric_limits<std::int32_t>::max();
    }
    if (value <= -2147483648.0) {
        return std::numeric_limits<std::int32_t>::min();
    }
    return static_cast<std::int32_t>(value);
}

template <typename Node>
void quantize_bounds(MinimumMaximumBounds const* parent, MinimumMaximumBounds* child, bool first, Node* node) {
    for (std::size_t axis = 0; axis != 3; ++axis) {
        auto const minimum = component(parent->minimum, axis);
        auto const maximum = component(parent->maximum, axis);
        auto const extent = maximum - minimum;
        auto const half = extent * 0.5f;
        auto& bound = first ? node->first_bounds[axis] : node->second_bounds[axis];
        auto const upper_bound_flag = first ? collision_first_upper_bound_flags[axis] : collision_second_upper_bound_flags[axis];
        if (!(half > 0x1p-22f)) {
            bound = 0;
            node->flags |= upper_bound_flag;
            continue;
        }
        auto child_minimum = component(child->minimum, axis);
        auto child_maximum = component(child->maximum, axis);
        child_minimum = child_minimum < minimum ? minimum : child_minimum;
        child_maximum = child_maximum > maximum ? maximum : child_maximum;
        auto const low_ratio = (child_minimum - minimum) / half;
        auto low = convert_to_int32(static_cast<double>(low_ratio) * QUANTIZATION_SCALE);
        low = low < QUANTIZATION_MAXIMUM ? low : QUANTIZATION_MAXIMUM;
        low = low > 0 ? low : 0;
        auto const high_ratio = (maximum - child_maximum) / half;
        auto const high_raw = convert_to_int32(static_cast<double>(high_ratio) * QUANTIZATION_SCALE);
        auto high = static_cast<std::int32_t>(static_cast<std::uint32_t>(QUANTIZATION_MAXIMUM) - static_cast<std::uint32_t>(high_raw));
        high = high < QUANTIZATION_MAXIMUM ? high : QUANTIZATION_MAXIMUM;
        high = high_raw > QUANTIZATION_MAXIMUM ? 0 : high;
        auto const widest = high > low ? high : low;
        std::int32_t low_code = 0;
        std::int32_t high_code = widest;
        if (static_cast<std::uint32_t>(low) >= static_cast<std::uint32_t>(QUANTIZATION_MAXIMUM - widest)) {
            bound = static_cast<std::uint8_t>(low);
            node->flags &= ~upper_bound_flag;
            low_code = low;
            high_code = QUANTIZATION_MAXIMUM;
        } else {
            bound = static_cast<std::uint8_t>(widest);
            node->flags |= upper_bound_flag;
        }
        auto const extent_double = static_cast<double>(extent);
        auto const minimum_double = static_cast<double>(minimum);
        auto const low_value = static_cast<double>(low_code) / QUANTIZATION_DIVISOR * extent_double + minimum_double;
        auto const high_value = static_cast<double>(high_code) / QUANTIZATION_DIVISOR * extent_double + minimum_double;
        component(child->minimum, axis) = static_cast<float>(low_value);
        component(child->maximum, axis) = static_cast<float>(high_value);
    }
}

void extend_bounds(MinimumMaximumBounds& bounds, TriangleBoundsRecord const& record) {
    if (record.minimum.x < bounds.minimum.x) {
        bounds.minimum.x = record.minimum.x;
    }
    if (record.maximum.x > bounds.maximum.x) {
        bounds.maximum.x = record.maximum.x;
    }
    if (record.minimum.y < bounds.minimum.y) {
        bounds.minimum.y = record.minimum.y;
    }
    if (record.maximum.y > bounds.maximum.y) {
        bounds.maximum.y = record.maximum.y;
    }
    if (record.minimum.z < bounds.minimum.z) {
        bounds.minimum.z = record.minimum.z;
    }
    if (record.maximum.z > bounds.maximum.z) {
        bounds.maximum.z = record.maximum.z;
    }
}

std::size_t split_axis(MinimumMaximumBounds const* box) {
    auto const half_x = (box->maximum.x - box->minimum.x) * 0.5f;
    auto const half_y = (box->maximum.y - box->minimum.y) * 0.5f;
    auto const half_z = (box->maximum.z - box->minimum.z) * 0.5f;
    std::size_t const axis = half_y > half_x ? 1 : 0;
    auto const half_axis = axis == 1 ? half_y : half_x;
    return half_z > half_axis ? 2 : axis;
}

template <typename Node, typename Index>
std::uint32_t build_nodes(Node* nodes, std::uint32_t node_index, TriangleBoundsRecord const* records, MinimumMaximumBounds const* box,
                          Index* indices, std::uint32_t count) {
    auto* const node = nodes + node_index;
    node->flags = CollisionNodeFlag{};
    auto const axis = split_axis(box);
    std::uint32_t left = 0;
    std::uint32_t right = 0;
    if (count != 0) {
        auto const middle = (component(box->minimum, axis) + component(box->maximum, axis)) * 0.5f;
        for (std::uint32_t step = 0; step != count; ++step) {
            auto const position = static_cast<Index>(left);
            auto const element = indices[position];
            if (component(records[element].centroid, axis) > middle) {
                ++left;
                continue;
            }
            ++right;
            auto const swap_position = static_cast<Index>(count - static_cast<Index>(right));
            indices[position] = indices[swap_position];
            indices[swap_position] = element;
        }
    }
    auto const degenerate = static_cast<Index>(left) == 0 || static_cast<Index>(right) == 0;
    auto const half_count = count >> 1;
    auto const left_count = static_cast<Index>(degenerate ? half_count : left);
    auto const right_count = static_cast<Index>(degenerate ? count - half_count : right);
    MinimumMaximumBounds first_bounds = {.minimum = records[indices[0]].minimum, .maximum = records[indices[0]].maximum};
    for (std::uint32_t position = 1; position < left_count; ++position) {
        extend_bounds(first_bounds, records[indices[position]]);
    }
    quantize_bounds(box, &first_bounds, true, node);
    std::uint32_t used;
    if (left_count == 1) {
        node->first_child = indices[0];
        node->flags |= CollisionNodeFlag::first_leaf;
        used = 1;
    } else {
        auto const first_child = static_cast<Index>(node_index + 1);
        node->first_child = first_child;
        used = build_nodes(nodes, first_child, records, &first_bounds, indices, static_cast<std::uint32_t>(left_count)) + 1;
    }
    auto* const second_indices = indices + left_count;
    MinimumMaximumBounds second_bounds = {.minimum = records[*second_indices].minimum, .maximum = records[*second_indices].maximum};
    for (std::uint32_t position = 1; position < right_count; ++position) {
        extend_bounds(second_bounds, records[second_indices[position]]);
    }
    quantize_bounds(box, &second_bounds, false, node);
    if (right_count == 1) {
        node->second_child = *second_indices;
        node->flags |= CollisionNodeFlag::second_leaf;
    } else {
        auto const second_child = static_cast<Index>(used + node_index);
        node->second_child = second_child;
        used = build_nodes(nodes, second_child, records, &second_bounds, second_indices, static_cast<std::uint32_t>(right_count)) + used;
    }
    return static_cast<Index>(used);
}

template <typename Node, typename Index>
void build_tree(std::vector<Node>& nodes, std::uint32_t count, Vector3<float> const* extent_corners, TriangleBoundsRecord const* records) {
    if (count == 0) {
        return;
    }
    MinimumMaximumBounds const extent_bounds = {.minimum = extent_corners[0], .maximum = extent_corners[1]};
    auto const* const extent = &extent_bounds;
    if (count == 1) {
        nodes = std::vector<Node>(1);
        auto* const node = nodes.data();
        node->first_child = 0;
        node->flags = CollisionNodeFlag::first_leaf;
        MinimumMaximumBounds first_bounds = {.minimum = records[0].minimum, .maximum = records[0].maximum};
        quantize_bounds(extent, &first_bounds, true, node);
        node->second_child = 0;
        node->second_bounds = {0, 0, 0};
        return;
    }
    nodes = std::vector<Node>(count - 1);
    std::vector<Index> indices(count);
    for (std::uint32_t index = 0; index != count; ++index) {
        indices[index] = static_cast<Index>(index);
    }
    build_nodes<Node, Index>(nodes.data(), 0, records, extent, indices.data(), count);
}
}

void CollisionTree::build_compact_triangle_tree(std::uint16_t count, Vector3<float> const* extent, TriangleBoundsRecord const* records) {
    build_tree<CompactCollisionNode, std::uint16_t>(compact.nodes, count, extent, records);
}

void CollisionTree::build_wide_triangle_tree(std::uint32_t count, Vector3<float> const* extent, TriangleBoundsRecord const* records) {
    build_tree<WideCollisionNode, std::uint32_t>(wide.nodes, count, extent, records);
}
}
