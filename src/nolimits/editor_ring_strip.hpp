#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct EditObject;

inline constexpr std::size_t EDITOR_RING_STRIP_MAXIMUM_POINTS = 0x20;

struct EditorRingStrip {
    std::array<engine::Vector3<float>, EDITOR_RING_STRIP_MAXIMUM_POINTS> ring_points;
    std::array<std::array<engine::Vector3<float>, EDITOR_RING_STRIP_MAXIMUM_POINTS>, 2> strip_positions;
    std::array<std::array<std::int32_t, EDITOR_RING_STRIP_MAXIMUM_POINTS>, 2> strip_colors;
    std::array<float, EDITOR_RING_STRIP_MAXIMUM_POINTS> angles;
    std::int32_t current_strip;
    std::int32_t advance_count;
    std::int32_t point_count;

    EditorRingStrip(float radius, std::int32_t requested_point_count);
    void transform_points(engine::Matrix4x3rm<float> const* matrix);
    void set_color(std::int32_t color);
    void set_point_color(std::int32_t index, std::int32_t color);
    void advance();
    void add_triangles(EditObject* edit_object) const;
};

}
