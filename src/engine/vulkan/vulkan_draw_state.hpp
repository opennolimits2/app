#pragma once

#include "engine/renderer_context.hpp"
#include "engine/vulkan/vulkan_sampler_cache.hpp"

#include <cstdint>

namespace engine::vulkan {

struct VulkanDrawState {
    bool culling_enabled = true;
    bool front_face_clockwise = false;
    bool polygon_offset_enabled = false;
    float polygon_offset_factor = 0.0f;
    float polygon_offset_units = 0.0f;
    float depth_near = 0.0f;
    float depth_far = 1.0f;
    ViewportRectangle viewport;
    float texture_lod_bias = 0.0f;
    std::int32_t texture_filtering_level = VulkanSamplerCache::UNSET_FILTERING_LEVEL;
};

}
