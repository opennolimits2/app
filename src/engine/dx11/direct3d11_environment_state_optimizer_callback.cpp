#include "engine/dx11/direct3d11_environment_state_optimizer_callback.hpp"

namespace engine::dx11 {

Direct3D11EnvironmentStateOptimizerCallback::Direct3D11EnvironmentStateOptimizerCallback(ShaderReflection const* shader_reflection)
    : reflection(shader_reflection) {
}

bool Direct3D11EnvironmentStateOptimizerCallback::keeps(EnvironmentState const* state) const {
    return reflection->env_register(state->parameter_index) != -1;
}

bool Direct3D11EnvironmentStateOptimizerCallback::merges(EnvironmentState const* first, EnvironmentState const* second) const {
    auto const first_location = reflection->env_register(first->parameter_index);
    auto const second_location = reflection->env_register(second->parameter_index);
    if (first_location == -1 || second_location == -1) {
        return false;
    }
    return second_location == first->count + first_location;
}

}
