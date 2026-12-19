#include "engine/lightwave/polygon_lwo2.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine::lightwave {
std::unique_ptr<Polygon_LWO2> Polygon_LWO2::create(std::int32_t vertex_count) {
    auto const clamped = vertex_count > 0 ? vertex_count : 0;
    return std::make_unique<Polygon_LWO2>(Polygon_LWO2{.surface = nullptr,
                                                       .vertex_count = clamped,
                                                       .vertices = std::vector<std::uint32_t>(static_cast<std::size_t>(clamped))});
}
}
