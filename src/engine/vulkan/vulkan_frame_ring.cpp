#include "engine/vulkan/vulkan_frame_ring.hpp"

#include "engine/log_function.hpp"
#include "engine/vulkan/vulkan_result.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace engine::vulkan {

bool VulkanFrameRing::initialize(VkDevice owning_device, VmaAllocator owning_allocator, VkDescriptorSetLayout uniform_layout, std::size_t frame_count,
                                 VkDeviceSize uniform_alignment, VkDeviceSize state_block_bytes, VkDeviceSize range_bytes) {
    device = owning_device;
    allocator = owning_allocator;
    layout = uniform_layout;
    alignment = std::max<VkDeviceSize>(uniform_alignment, 16);
    state_range = state_block_bytes;
    environment_range_size = range_bytes;
    frames.clear();
    frames.resize(frame_count);
    frame_index = 0;
    return true;
}

void VulkanFrameRing::shutdown() {
    frames.clear();
    pools.clear();
    sets_in_last_pool = 0;
    device = VK_NULL_HANDLE;
}

void VulkanFrameRing::begin_frame(std::size_t frame_slot) {
    if (frame_slot >= frames.size()) {
        return;
    }
    frame_index = frame_slot;
    ++serial;
    auto& frame = frames[frame_index];
    frame.current = 0;
    frame.used = 0;
}

void VulkanFrameRing::flush_writes() const {
    if (frames.empty()) {
        return;
    }
    auto const& frame = frames[frame_index];
    for (std::size_t index = 0; index < frame.chunks.size() && index <= frame.current; ++index) {
        frame.chunks[index].buffer.flush(0, VK_WHOLE_SIZE);
    }
}

std::uint64_t VulkanFrameRing::frame_serial() const {
    return serial;
}

VkDeviceSize VulkanFrameRing::environment_range_bytes() const {
    return environment_range_size;
}

VkDeviceSize VulkanFrameRing::maximum_allocation() const {
    return CHUNK_BYTES - UNIFORM_RANGE;
}

std::optional<VulkanFrameRing::Allocation> VulkanFrameRing::allocate(VkDeviceSize size) {
    if (frames.empty() || size > maximum_allocation()) {
        return std::nullopt;
    }
    auto& frame = frames[frame_index];
    auto offset = (frame.used + alignment - 1) / alignment * alignment;
    if (frame.chunks.empty() || offset + std::max(size, UNIFORM_RANGE) > CHUNK_BYTES) {
        if (!frame.chunks.empty()) {
            ++frame.current;
        }
        if (frame.current >= frame.chunks.size() && !add_chunk(frame)) {
            return std::nullopt;
        }
        offset = 0;
    }
    auto& chunk = frame.chunks[frame.current];
    frame.used = offset + size;
    return Allocation{
        .buffer = chunk.buffer.get(),
        .descriptor_set = chunk.descriptor_set,
        .offset = offset,
        .data = chunk.buffer.data() + offset,
    };
}

bool VulkanFrameRing::add_chunk(Frame& frame) {
    auto created = VulkanBuffer::create(allocator, CHUNK_BYTES,
                                        VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                                        VulkanBuffer::Access::host_write);
    if (!created.has_value() || created->data() == nullptr) {
        log_error("Vulkan: cannot create frame ring buffer\n");
        return false;
    }
    auto const descriptor_set = create_descriptor_set(created->get());
    if (descriptor_set == VK_NULL_HANDLE) {
        return false;
    }
    frame.chunks.push_back({.buffer = std::move(*created), .descriptor_set = descriptor_set});
    frame.current = frame.chunks.size() - 1;
    return true;
}

VkDescriptorSet VulkanFrameRing::create_descriptor_set(VkBuffer buffer) {
    if (pools.empty() || sets_in_last_pool == DESCRIPTOR_SETS_PER_POOL) {
        VkDescriptorPoolSize const size = {.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .descriptorCount = DESCRIPTOR_SETS_PER_POOL * 4};
        VkDescriptorPoolCreateInfo const description = {
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
            .maxSets = DESCRIPTOR_SETS_PER_POOL,
            .poolSizeCount = 1,
            .pPoolSizes = &size,
        };
        VkDescriptorPool pool = VK_NULL_HANDLE;
        if (!VulkanResult::succeeded(vkCreateDescriptorPool(device, &description, nullptr, &pool), "vkCreateDescriptorPool")) {
            return VK_NULL_HANDLE;
        }
        pools.emplace_back(device, pool, vkDestroyDescriptorPool);
        sets_in_last_pool = 0;
    }
    auto const pool = pools.back().get();
    VkDescriptorSetAllocateInfo const allocation = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = pool,
        .descriptorSetCount = 1,
        .pSetLayouts = &layout,
    };
    VkDescriptorSet descriptor_set = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkAllocateDescriptorSets(device, &allocation, &descriptor_set), "vkAllocateDescriptorSets")) {
        return VK_NULL_HANDLE;
    }
    ++sets_in_last_pool;
    std::array const buffers = {
        VkDescriptorBufferInfo{.buffer = buffer, .offset = 0, .range = state_range},
        VkDescriptorBufferInfo{.buffer = buffer, .offset = 0, .range = UNIFORM_RANGE},
        VkDescriptorBufferInfo{.buffer = buffer, .offset = 0, .range = UNIFORM_RANGE},
        VkDescriptorBufferInfo{.buffer = buffer, .offset = 0, .range = environment_range_size},
    };
    std::array<VkWriteDescriptorSet, 4> writes = {};
    for (std::uint32_t binding = 0; binding < writes.size(); ++binding) {
        writes[binding] = {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = descriptor_set,
            .dstBinding = binding,
            .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,
            .pBufferInfo = &buffers[binding],
        };
    }
    vkUpdateDescriptorSets(device, static_cast<std::uint32_t>(writes.size()), writes.data(), 0, nullptr);
    return descriptor_set;
}

}
