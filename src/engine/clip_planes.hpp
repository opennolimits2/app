#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>

namespace engine {
struct ClipPlanes {
    std::int32_t count = 0;
    std::array<Plane<float>, 32> planes;

    ClipPlanes() = default;
    ClipPlanes(ClipPlanes const& other);
    ClipPlanes& operator=(ClipPlanes const& other);
};

void set_clip_plane(Plane<float> const* plane);
void clear_clip_plane();
}
