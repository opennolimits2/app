#pragma once

#include "engine/universal_render_program_env_state_optimizer_callback.hpp"

namespace engine::vulkan {

struct VulkanShader;

struct VulkanEnvironmentStateOptimizerCallback : UniversalRenderProgramEnvStateOptimizerCallback {
    VulkanShader const* shader = nullptr;

    explicit VulkanEnvironmentStateOptimizerCallback(VulkanShader const* optimized_shader);
    bool keeps(EnvironmentState const* state) const override;
    bool merges(EnvironmentState const* first, EnvironmentState const* second) const override;
};

}
