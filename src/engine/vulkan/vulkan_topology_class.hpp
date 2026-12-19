#pragma once

#include <cstdint>

namespace engine::vulkan {

enum class VulkanTopologyClass : std::uint8_t {
    triangles = 0,
    lines = 1,
    points = 2,
};

}
