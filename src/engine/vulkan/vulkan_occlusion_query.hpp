#pragma once

#include "engine/occlusion_query.hpp"
#include "engine/vulkan/vulkan.hpp"

#include <cstdint>
#include <optional>

namespace engine::vulkan {

struct VulkanQueryPool;

struct VulkanOcclusionQuery : OcclusionQuery {
    enum class State : std::uint8_t {
        idle = 0,
        running = 1,
        ended = 2,
    };

    std::optional<std::uint32_t> first_slot;
    bool query_open = false;
    State state = State::idle;

    explicit VulkanOcclusionQuery(QueryType type);
    ~VulkanOcclusionQuery() override;
    void begin() override;
    void end() override;
    bool fetch_result() override;

    bool create_queries();
    bool queries_valid() const;
    void close_before_rendering_ends(VkCommandBuffer commands);

private:
    VulkanQueryPool& pool() const;
};

}
