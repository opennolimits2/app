#include "engine/vulkan/vulkan_occlusion_query.hpp"

#include "engine/log_function.hpp"
#include "engine/vulkan/vulkan_query_lease.hpp"
#include "engine/vulkan/vulkan_query_pool.hpp"
#include "engine/vulkan/vulkan_renderer.hpp"

namespace engine::vulkan {

VulkanOcclusionQuery::VulkanOcclusionQuery(QueryType type) : OcclusionQuery(type) {}

VulkanOcclusionQuery::~VulkanOcclusionQuery() {
    auto* const renderer = VulkanRenderer::instance();
    if (!first_slot.has_value() || renderer == nullptr) {
        return;
    }
    renderer->deletion_queue.retire(VulkanQueryLease(&pool(), *first_slot));
}

VulkanQueryPool& VulkanOcclusionQuery::pool() const {
    auto* const renderer = VulkanRenderer::instance();
    return query_type == QueryType::samples_passed ? renderer->occlusion_query_pool : renderer->timestamp_query_pool;
}

bool VulkanOcclusionQuery::create_queries() {
    if (!pool().valid()) {
        return false;
    }
    first_slot = pool().acquire();
    state = State::idle;
    if (!first_slot.has_value()) {
        log_error("Failed to create %s query: no free slot\n", query_type == QueryType::samples_passed ? "occlusion" : "timestamp");
    }
    return first_slot.has_value();
}

bool VulkanOcclusionQuery::queries_valid() const {
    return first_slot.has_value();
}

void VulkanOcclusionQuery::begin() {
    if (!first_slot.has_value() || state != State::idle) {
        return;
    }
    auto* const renderer = VulkanRenderer::instance();
    auto& context = renderer->context;
    pool().reset(*first_slot);
    result = 0;
    if (query_type == QueryType::samples_passed) {
        if (!context.begin_rendering()) {
            return;
        }
        vkCmdBeginQuery(context.commands(), pool().get(), *first_slot, VK_QUERY_CONTROL_PRECISE_BIT);
        context.open_query = this;
        query_open = true;
    } else {
        auto* const commands = renderer->current_commands();
        if (commands == VK_NULL_HANDLE) {
            return;
        }
        vkCmdWriteTimestamp2(commands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, pool().get(), *first_slot);
    }
    state = State::running;
}

void VulkanOcclusionQuery::end() {
    if (!first_slot.has_value() || state != State::running) {
        return;
    }
    auto* const renderer = VulkanRenderer::instance();
    auto& context = renderer->context;
    result = 0;
    if (query_type == QueryType::samples_passed) {
        if (query_open) {
            vkCmdEndQuery(context.commands(), pool().get(), *first_slot);
            query_open = false;
            context.open_query = nullptr;
        }
    } else {
        auto* const commands = renderer->current_commands();
        if (commands == VK_NULL_HANDLE) {
            state = State::idle;
            return;
        }
        vkCmdWriteTimestamp2(commands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, pool().get(), *first_slot + 1);
    }
    state = State::ended;
}

void VulkanOcclusionQuery::close_before_rendering_ends(VkCommandBuffer commands) {
    if (!query_open) {
        return;
    }
    vkCmdEndQuery(commands, pool().get(), *first_slot);
    query_open = false;
}

bool VulkanOcclusionQuery::fetch_result() {
    if (!first_slot.has_value()) {
        result = 0;
        return true;
    }
    if (state == State::idle) {
        return true;
    }
    if (state != State::ended) {
        return false;
    }
    std::uint64_t values[2] = {};
    auto available = false;
    if (!pool().read(*first_slot, values, &available)) {
        result = 0;
        state = State::idle;
        return true;
    }
    if (!available) {
        return false;
    }
    if (query_type == QueryType::samples_passed) {
        result = values[0];
    } else {
        auto const period = static_cast<double>(VulkanRenderer::instance()->physical_device_properties().limits.timestampPeriod);
        result = static_cast<std::uint64_t>(static_cast<double>(values[1] - values[0]) * period);
    }
    state = State::idle;
    return true;
}

}
