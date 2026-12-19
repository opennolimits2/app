#pragma once

#include "engine/index_buffer.hpp"
#include "engine/vulkan/vulkan_buffer.hpp"

#include <cstdint>

namespace engine::vulkan {

struct VulkanIndexBuffer : IndexBuffer {
    VulkanBuffer buffer;
    std::uint64_t byte_size = 0;

    explicit VulkanIndexBuffer(bool pooled);
    ~VulkanIndexBuffer() override;
    void lock() override;
    void unlock() override;
    void upload_if_pending() override;

    void upload();
    void release_buffer();
};

}
