#include "engine/vulkan/vulkan_environment_state_optimizer_callback.hpp"

#include "engine/vulkan/vulkan_shader.hpp"

namespace engine::vulkan {

VulkanEnvironmentStateOptimizerCallback::VulkanEnvironmentStateOptimizerCallback(VulkanShader const* optimized_shader) : shader(optimized_shader) {}

bool VulkanEnvironmentStateOptimizerCallback::keeps(EnvironmentState const* state) const {
    return shader->queue_location(state->parameter_index).has_value();
}

bool VulkanEnvironmentStateOptimizerCallback::merges(EnvironmentState const* first, EnvironmentState const* second) const {
    auto const first_location = shader->queue_location(first->parameter_index);
    auto const second_location = shader->queue_location(second->parameter_index);
    if (!first_location.has_value() || !second_location.has_value()) {
        return false;
    }
    return *second_location == first->count + *first_location;
}

}
