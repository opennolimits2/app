#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/matrix.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/vector.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/support_profile_shape.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <map>

namespace nolimits {
struct CreationMeshBuilder;

struct CapTemplate {
    double perimeter = 0;
    float parameter = 0;
    std::int32_t side_count = 0;
    std::int32_t circle_vertex_count = 0;
    std::int32_t cap_vertex_count = 0;
    std::int32_t cap_triangle_count = 0;
    SupportProfileShape shape = SupportProfileShape::box;
    bool chamfered = false;
    bool uses_triangle_fan = false;
    std::array<CapPoint, 24> points;
    std::array<std::int32_t, 12> side_first_vertices;
    std::array<std::array<std::int32_t, 3>, 12> triangles = {};

    CapTemplate(SupportProfileShape template_shape, bool template_chamfered, float width, float height, float thickness, float template_parameter);
    void build(float width, float height, float thickness);

    void add_faces(CreationMeshBuilder* builder, bool flipped) const;
    void add_ring(CreationMeshBuilder* builder, ProfileRingSetup const& setup, engine::Matrix4x3rm<float> const& frame) const;
    void add_cap(CreationMeshBuilder* builder, ProfileRingSetup const& setup, engine::Matrix4x3rm<float> const& frame, bool flipped) const;
    void place_in_cap(std::size_t index, engine::Vector2<float> position, engine::Vector2<float> normal);
    void add_cap_triangle(std::int32_t first, std::int32_t second, std::int32_t third);
    void finish_fan(std::int32_t sides);
    void count_and_measure();

private:
    template <typename Element, std::size_t count>
    static void write_elements(std::array<Element, count>& destination, std::size_t first, std::initializer_list<Element> values);
    void place(std::size_t index, engine::Vector2<float> position, engine::Vector2<float> normal);
};
}
