#include "nolimits/editor_ring_strip.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/edit_object.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {

namespace {

constexpr std::int32_t MINIMUM_POINT_COUNT = 3;

}

EditorRingStrip::EditorRingStrip(float radius, std::int32_t requested_point_count) {
    auto const limited_count = requested_point_count < static_cast<std::int32_t>(EDITOR_RING_STRIP_MAXIMUM_POINTS)
                                   ? requested_point_count
                                   : static_cast<std::int32_t>(EDITOR_RING_STRIP_MAXIMUM_POINTS);
    auto const count = limited_count > MINIMUM_POINT_COUNT ? limited_count : MINIMUM_POINT_COUNT;
    point_count = count;
    current_strip = 0;
    auto const float_count = static_cast<float>(count);
    for (std::int32_t index = 0; index < count; ++index) {
        auto const angle = static_cast<float>(index) / float_count * engine::radians(360.0f);
        angles[static_cast<std::size_t>(index)] = angle;
        auto const sine = std::sin(angle);
        auto const cosine = std::cos(angle);
        ring_points[static_cast<std::size_t>(index)] = {.x = sine * radius, .y = cosine * radius, .z = 0.0f};
    }
    advance_count = 0;
}

void EditorRingStrip::transform_points(engine::Matrix4x3rm<float> const* matrix) {
    for (std::int32_t index = point_count - 1; index >= 0; --index) {
        engine::Vector3<float> transformed;
        engine::transform_point_matrix4x3rm_dispatched(*matrix, ring_points[static_cast<std::size_t>(index)], transformed);
        strip_positions[static_cast<std::size_t>(current_strip)][static_cast<std::size_t>(index)] = transformed;
    }
}

void EditorRingStrip::set_color(std::int32_t color) {
    for (std::int32_t index = point_count - 1; index >= 0; --index) {
        strip_colors[static_cast<std::size_t>(current_strip)][static_cast<std::size_t>(index)] = color;
    }
}

void EditorRingStrip::set_point_color(std::int32_t index, std::int32_t color) {
    if (index < 0 || point_count <= index) {
        return;
    }
    strip_colors[static_cast<std::size_t>(current_strip)][static_cast<std::size_t>(index)] = color;
}

void EditorRingStrip::advance() {
    current_strip = 1 & ~current_strip;
    advance_count = advance_count + 1;
}

void EditorRingStrip::add_triangles(EditObject* edit_object) const {
    if (advance_count < 1) {
        return;
    }
    auto const current = static_cast<std::size_t>(current_strip);
    auto const previous = static_cast<std::size_t>(~current_strip & 1);
    auto const last = static_cast<std::size_t>(static_cast<std::uint32_t>(point_count - 1));
    auto const& previous_positions = strip_positions[previous];
    auto const& current_positions = strip_positions[current];
    auto const& previous_colors = strip_colors[previous];
    auto const& current_colors = strip_colors[current];
    if (point_count >= 2) {
        for (std::size_t index = 0; index != last; ++index) {
            edit_object->add_colored_triangle(&previous_positions[index], static_cast<std::uint32_t>(previous_colors[index]), &previous_positions[index + 1],
                                              static_cast<std::uint32_t>(previous_colors[index + 1]), &current_positions[index + 1],
                                              static_cast<std::uint32_t>(current_colors[index + 1]));
            edit_object->add_colored_triangle(&previous_positions[index], static_cast<std::uint32_t>(previous_colors[index]), &current_positions[index + 1],
                                              static_cast<std::uint32_t>(current_colors[index + 1]), &current_positions[index],
                                              static_cast<std::uint32_t>(current_colors[index]));
        }
    }
    if (point_count == 0) {
        return;
    }
    edit_object->add_colored_triangle(&previous_positions[last], static_cast<std::uint32_t>(previous_colors[last]), &previous_positions[0],
                                      static_cast<std::uint32_t>(previous_colors[0]), &current_positions[0], static_cast<std::uint32_t>(current_colors[0]));
    edit_object->add_colored_triangle(&previous_positions[last], static_cast<std::uint32_t>(previous_colors[last]), &current_positions[0],
                                      static_cast<std::uint32_t>(current_colors[0]), &current_positions[last], static_cast<std::uint32_t>(current_colors[last]));
}

}
