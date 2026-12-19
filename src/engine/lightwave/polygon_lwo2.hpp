#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace engine::lightwave {
struct Polygon_LWO2;
struct Surface_LWO2;

struct Polygon_LWO2 {
    Surface_LWO2* surface = nullptr;
    std::int32_t vertex_count = 0;
    std::vector<std::uint32_t> vertices;

    static std::unique_ptr<Polygon_LWO2> create(std::int32_t vertex_count);
};
}
