#pragma once

#include <cstdint>

namespace engine::vulkan {

enum class VulkanTextureKind : std::uint8_t {
    none = 0,
    two_dimensional = 1,
    cube = 2,
    shadow = 3,
    multisampled = 4,
};

}
