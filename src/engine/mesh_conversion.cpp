#include "engine/mesh_conversion.hpp"

#include "engine/allege.hpp"
#include "engine/exact_vector2_order.hpp"
#include "engine/exact_vector3_order.hpp"
#include "engine/face_list.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/model.hpp"
#include "engine/node_cache.hpp"
#include "engine/scalar_math.hpp"
#include "engine/string_tools.hpp"
#include "engine/tolerance_vector3_order.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

namespace {

constexpr double SPOT_ANGLE_RANGE = 90.0;
constexpr double SPOT_TABLE_STEPS = 8.0;
constexpr std::int32_t SPOT_TABLE_LAST_INDEX = 8;
constexpr std::array<std::array<float, 9>, 9> SPOT_EXPONENT_TABLE = {{
        {{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}},
        {{90.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}},
        {{60.0f, 40.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}},
        {{30.0f, 20.0f, 8.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}},
        {{9.0f, 8.4f, 7.6f, 7.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}},
        {{7.0f, 6.4f, 5.0f, 4.2f, 3.0f, 0.0f, 0.0f, 0.0f, 0.0f}},
        {{4.2f, 4.1f, 4.0f, 3.6f, 3.0f, 2.0f, 0.0f, 0.0f, 0.0f}},
        {{3.5f, 2.8f, 2.0f, 1.6f, 1.1f, 0.9f, 0.5f, 0.0f, 0.0f}},
        {{3.0f, 2.5f, 2.0f, 1.5f, 1.2f, 1.1f, 1.0f, 0.5f, 0.0f}},
}};

float spot_exponent_table_value(std::int32_t row, std::int32_t column) {
    return SPOT_EXPONENT_TABLE[static_cast<std::size_t>(row)][static_cast<std::size_t>(column)];
}

struct SpotTablePosition {
    std::int32_t index;
    float fraction;
};

SpotTablePosition spot_table_position(float position) {
    if (position <= 0.0f) {
        return {.index = 0, .fraction = 0.0f};
    }
    if (position >= 8.0f) {
        return {.index = SPOT_TABLE_LAST_INDEX, .fraction = 0.0f};
    }
    auto const index = static_cast<std::int32_t>(position);
    return {.index = index, .fraction = position - static_cast<float>(index)};
}

constexpr std::size_t HEAD_POSITION_CAPACITY = 0x211;
constexpr std::size_t HEAD_SMALL_POSITION_COUNT = 0x89;

}

std::vector<Vector3<float>> MeshBase::unique_positions() const {
    std::vector<Vector3<float>> positions;
    positions.reserve(HEAD_POSITION_CAPACITY);
    auto const count = static_cast<std::int32_t>(node_container()->triangle_count());
    for (std::int32_t index = 0; index < count; ++index) {
        std::array<std::int32_t, 3> corners;
        node_container()->triangle(index, corners, nullptr);
        for (auto const corner : corners) {
            Vertex vertex;
            get_vertex(static_cast<std::uint32_t>(corner), &vertex);
            auto const& position = vertex.position;
            auto const known = std::ranges::any_of(positions, [&](Vector3<float> const& existing) {
                return existing.x == position.x && existing.y == position.y && existing.z == position.z;
            });
            if (!known) {
                positions.push_back(position);
            }
        }
    }
    return positions;
}

void Model::convert_head_node(std::int32_t index, bool skip_z_rotation) {
    auto const node = node_reference(index);
    auto* const owner = node->owner.get();
    if (owner == nullptr) {
        return;
    }
    if (owner->mesh == nullptr) {
        return;
    }
    auto const mesh = owner->mesh;
    if (!starts_with(node->name.c_str(), "HEAD")) {
        return;
    }
    for (auto const& other : nodes) {
        if (other->parent.get() == node.get()) {
            return;
        }
    }
    auto const positions = mesh->unique_positions();
    if (positions.size() != HEAD_SMALL_POSITION_COUNT && positions.size() != HEAD_POSITION_CAPACITY) {
        return;
    }
    auto created = create_node();
    created->set_name(node->name);
    NodeCache cache;
    auto const runtime = cache.acquire(node.get());
    runtime->update(0.0);
    Matrix4x3rm<float> matrix = runtime->hierarchy;
    matrix.normalize_axes();
    matrix.rotate_locally_around_y(engine::radians(-90.0f));
    if (!skip_z_rotation) {
        matrix.rotate_locally_around_z(engine::radians(-90.0f));
    }
    auto transform = create_camera_transform();
    *transform = matrix;
    created->set_camera_transform(transform);
    created->assign(*node.get());
    created->assign_parent(node->parent.get());
    add_node(created.get());
    remove_node_object(node.get());
    for (auto const& other : nodes) {
        ASSERT(other.get() != node.get());
        auto const* const other_owner = other->owner.get();
        if (other_owner == nullptr) {
            continue;
        }
        if (other_owner->mesh.get() == mesh.get()) {
            return;
        }
    }
    remove_mesh_object(mesh.get());
}

namespace {
std::uint32_t order_bits(float value) {
    auto const bits = std::bit_cast<std::uint32_t>(value);
    return bits == 0x80000000 ? 0 : bits;
}

}

bool ExactVector3Order::operator()(Vector3<float> const& left, Vector3<float> const& right) const {
    if (order_bits(left.x) != order_bits(right.x)) {
        return order_bits(left.x) < order_bits(right.x);
    }
    if (order_bits(left.y) != order_bits(right.y)) {
        return order_bits(left.y) < order_bits(right.y);
    }
    return order_bits(left.z) < order_bits(right.z);
}

bool ExactVector2Order::operator()(Vector2<float> const& left, Vector2<float> const& right) const {
    if (order_bits(left.x) != order_bits(right.x)) {
        return order_bits(left.x) < order_bits(right.x);
    }
    return order_bits(left.y) < order_bits(right.y);
}

template <typename Value, typename Order, std::int32_t assert_line>
ValueIndices<Value, Order, assert_line>::ValueIndices(std::size_t maximum_count) : maximum_count(maximum_count) {}

template <typename Value, typename Order, std::int32_t assert_line>
void ValueIndices<Value, Order, assert_line>::clear(ValueIndices* indices) {
    indices->lookup.clear();
    indices->values.clear();
}

template <typename Value, typename Order, std::int32_t assert_line>
void ValueIndices<Value, Order, assert_line>::reserve(std::size_t count) {
    values.reserve(count);
}

template <typename Value, typename Order, std::int32_t assert_line>
std::size_t ValueIndices<Value, Order, assert_line>::index_or_add(Value const& value) {
    auto const found = lookup.find(value);
    if (found != lookup.end()) {
        return found->second;
    }
    auto const count = values.size();
    ASSERT(count <= maximum_count);
    values.push_back(value);
    lookup.emplace(value, count);
    return count;
}

template struct ValueIndices<Vector3<float>, ExactVector3Order, 0x10f>;
template struct ValueIndices<Vector2<float>, ExactVector2Order, 0x13d>;
template struct ValueIndices<Vector3<float>, ToleranceVector3Order, 0x182>;
template struct ValueIndices<std::uint32_t, std::less<std::uint32_t>, 0x1ab>;

float spot_exponent(float cone_half_angle, float hotspot_half_angle) {
    auto const row = spot_table_position(static_cast<float>(static_cast<double>(cone_half_angle) / SPOT_ANGLE_RANGE * SPOT_TABLE_STEPS));
    auto const column = spot_table_position(static_cast<float>(static_cast<double>(hotspot_half_angle) / SPOT_ANGLE_RANGE * SPOT_TABLE_STEPS));
    auto const corner = spot_exponent_table_value(row.index, column.index);
    float row_step_corner;
    float column_step_corner;
    float diagonal_corner;
    if (column.index >= SPOT_TABLE_LAST_INDEX) {
        row_step_corner = row.index <= 7 ? spot_exponent_table_value(row.index + 1, column.index) : corner;
        column_step_corner = corner;
        diagonal_corner = corner;
    } else if (row.index >= SPOT_TABLE_LAST_INDEX) {
        row_step_corner = corner;
        column_step_corner = spot_exponent_table_value(row.index, column.index + 1);
        diagonal_corner = corner;
    } else {
        row_step_corner = spot_exponent_table_value(row.index + 1, column.index);
        column_step_corner = spot_exponent_table_value(row.index, column.index + 1);
        diagonal_corner = spot_exponent_table_value(row.index + 1, column.index + 1);
    }
    auto const row_complement = 1.0f - row.fraction;
    auto const near_row = row_complement * corner + row.fraction * row_step_corner;
    auto const far_row = row_complement * column_step_corner + row.fraction * diagonal_corner;
    auto const column_complement = 1.0f - column.fraction;
    auto const blended = column_complement * near_row + column.fraction * far_row;
    auto const rounded = blended + (!(blended >= 0.0f) ? -0.49999988f : 0.5f);
    return static_cast<float>(static_cast<std::int32_t>(rounded));
}

}
