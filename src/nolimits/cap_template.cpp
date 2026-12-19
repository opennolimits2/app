#include "nolimits/cap_template.hpp"

#include "engine/allege.hpp"
#include "engine/vector.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::int32_t MAX_TRIANGLES = 12;
}

void CapTemplate::place(std::size_t index, engine::Vector2<float> position, engine::Vector2<float> normal) {
    points[index].position = position;
    points[index].normal = normal;
}

void CapTemplate::place_in_cap(std::size_t index, engine::Vector2<float> position, engine::Vector2<float> normal) {
    place(index, position, normal);
    points[index].in_cap = true;
}

void CapTemplate::add_cap_triangle(std::int32_t first, std::int32_t second, std::int32_t third) {
    ASSERT(cap_triangle_count < MAX_TRIANGLES);
    triangles[static_cast<std::size_t>(cap_triangle_count)] = {first, second, third};
    ++cap_triangle_count;
}

void CapTemplate::finish_fan(std::int32_t sides) {
    side_count = sides;
    uses_triangle_fan = true;
    cap_vertex_count = 0;
}

void CapTemplate::count_and_measure() {
    auto const circle_vertices = circle_vertex_count;
    cap_vertex_count = 0;
    for (std::int32_t index = 0; index < circle_vertices; ++index) {
        if (points[static_cast<std::size_t>(index)].in_cap) {
            ++cap_vertex_count;
        }
    }
    for (std::int32_t index = 0; index < cap_triangle_count; ++index) {
        for (auto const vertex : triangles[static_cast<std::size_t>(index)]) {
            ASSERT(vertex >= 0 && vertex < cap_vertex_count);
        }
    }
    perimeter = 0;
    if (circle_vertices <= 1) {
        return;
    }
    auto length = 0.0;
    for (std::int32_t index = 1; index < circle_vertices; ++index) {
        auto const& previous = points[static_cast<std::size_t>(index - 1)].position;
        auto const& current = points[static_cast<std::size_t>(index)].position;
        auto const dx = current.x - previous.x;
        auto const dy = current.y - previous.y;
        length += static_cast<double>(std::sqrt(dx * dx + dy * dy));
    }
    perimeter = length;
}

CapTemplate::CapTemplate(SupportProfileShape template_shape, bool template_chamfered, float width, float height, float thickness,
                         float template_parameter)
    : parameter(template_parameter), shape(template_shape), chamfered(template_chamfered) {
    for (auto& point : points) {
        point.position = {.x = 0, .y = 0};
        point.normal = {.x = 0, .y = 0};
        point.in_cap = false;
    }
    build(width, height, thickness);
}

void CapTemplate::add_faces(CreationMeshBuilder* builder, bool flipped) const {
    auto const first_vertex = builder->vertex_count() - cap_vertex_count;
    if (uses_triangle_fan) {
        builder->add_triangle_fan(first_vertex, cap_vertex_count, flipped);
        return;
    }
    for (std::int32_t index = 0; index < cap_triangle_count; ++index) {
        auto const& triangle = triangles[static_cast<std::size_t>(index)];
        if (flipped) {
            builder->add_face(triangle[2] + first_vertex, triangle[1] + first_vertex, triangle[0] + first_vertex, nullptr);
        } else {
            builder->add_face(triangle[0] + first_vertex, triangle[1] + first_vertex, triangle[2] + first_vertex, nullptr);
        }
    }
}
}
