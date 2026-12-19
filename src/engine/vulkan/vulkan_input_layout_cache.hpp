#pragma once

#include "engine/vulkan/vulkan_input_layout.hpp"

#include <cstdint>
#include <deque>
#include <mutex>

namespace engine::vulkan {

struct VulkanInputLayoutCache {
    std::uint32_t identify(VulkanInputLayout const& layout);
    VulkanInputLayout const& layout(std::uint32_t identifier);
    void clear();

private:
    std::mutex mutex;
    std::deque<VulkanInputLayout> layouts;
};

}
