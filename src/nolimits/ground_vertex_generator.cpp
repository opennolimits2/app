#include "nolimits/ground_vertex_generator.hpp"

#include "engine/color.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "engine/standard_mesh.hpp"
#include "nolimits/background_generator.hpp"
#include "nolimits/park_destruction.hpp"
#include "nolimits/terrain.hpp"

#include <algorithm>
#include <cstdint>

namespace nolimits {
float GroundVertexGenerator::ground_texture_coordinate(float texel, std::int32_t resolution, float resolution_float) {
    auto const bias = texel >= 0 ? 0.5f : -0.49999988f;
    auto const rounded = static_cast<std::int32_t>(texel + bias);
    auto const limited = rounded > 0 ? std::min(rounded, resolution - 1) : 0;
    return engine::unit_clamped(static_cast<float>(limited) / resolution_float);
}

void GroundVertexGenerator::generate_vertices(std::int32_t const& first, std::int32_t const& last) const {
    auto const begin = first;
    auto const end = last;
    if (begin >= end) {
        return;
    }
    auto const& background = *generator;
    for (auto index = begin; index != end; ++index) {
        auto& vertex = mesh->vertices[static_cast<std::uint32_t>(index)];
        vertex.normal = {};
        if (vertex.position.x == 0 && vertex.position.z == 0) {
            vertex.position.y = background.blend_half_size * -2.0f + 0.0f;
        } else {
            vertex.position.y = background.ground_height(vertex.position.x, vertex.position.y, vertex.position.z, true);
        }
        vertex.color = 0xffffffffU;
        auto const blend = background_blend_factor(background.blend_half_size, background.blend_radius, vertex.position.x, vertex.position.z);
        auto const shifted = engine::unit_clamped(blend * 2.0f + -0.5f);
        engine::PackedColor color = {.channels = vertex.color};
        color.set_alpha_fraction(engine::Spline::interpolate_hermite(shifted, 1.0f, 0.0f, 0.0f, 0.0f));
        vertex.color = color.channels;
        auto const radius = background.blend_radius;
        auto const resolution = background.texture_resolution;
        auto const resolution_float = static_cast<float>(resolution);
        auto const cell = radius / resolution_float;
        auto const relative_x = (vertex.position.x - cell) / radius;
        auto const relative_z = (vertex.position.z - cell) / radius;
        auto const texel_u = (relative_x + 1.0f) * 0.5f * resolution_float;
        auto const texel_v = (1.0f - relative_z) * 0.5f * resolution_float;
        vertex.texture_coordinates[0] = {.x = ground_texture_coordinate(texel_u, resolution, resolution_float),
                                         .y = ground_texture_coordinate(texel_v, resolution, resolution_float)};
    }
}
}
