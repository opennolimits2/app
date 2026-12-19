#pragma once

#include "engine/vector.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {


void triangulate_polygon(float const* positions, std::size_t count, std::size_t stride, std::vector<std::uint64_t>& triangles);

}
