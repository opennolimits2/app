#pragma once

#include "nolimits/background_generator.hpp"
#include "nolimits/environment.hpp"

#include <cstdint>

namespace engine {
struct StandardMesh;
}

namespace nolimits {
struct GroundVertexGenerator {
    engine::StandardMesh* mesh = nullptr;
    BackgroundGenerator const* generator = nullptr;

    void generate_vertices(std::int32_t const& first, std::int32_t const& last) const;

private:
    static float ground_texture_coordinate(float texel, std::int32_t resolution, float resolution_float);
};
}
