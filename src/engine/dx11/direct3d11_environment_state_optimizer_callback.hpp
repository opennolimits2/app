#pragma once

#include "engine/dx11/shader_reflection.hpp"
#include "engine/universal_render_program_env_state_optimizer_callback.hpp"

namespace engine::dx11 {

struct Direct3D11EnvironmentStateOptimizerCallback : UniversalRenderProgramEnvStateOptimizerCallback {
    ShaderReflection const* reflection = nullptr;

    explicit Direct3D11EnvironmentStateOptimizerCallback(ShaderReflection const* shader_reflection);
    bool keeps(EnvironmentState const* state) const override;
    bool merges(EnvironmentState const* first, EnvironmentState const* second) const override;
};

}
