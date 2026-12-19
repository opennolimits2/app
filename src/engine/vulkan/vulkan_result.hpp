#pragma once

#include "engine/vulkan/vulkan.hpp"

namespace engine::vulkan {

struct VulkanResult {
    static char const* text(VkResult result);
    static bool succeeded(VkResult result, char const* action);
};

}
