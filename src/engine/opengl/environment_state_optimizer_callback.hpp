#pragma once

#include "engine/environment_state.hpp"
#include "engine/matrix_state.hpp"
#include "engine/opengl/opengl_program.hpp"
#include "engine/universal_render_program_env_state_optimizer_callback.hpp"

#include <array>
#include <memory>

namespace engine::opengl {
struct EnvironmentStateOptimizerCallback : UniversalRenderProgramEnvStateOptimizerCallback {
    std::shared_ptr<GL3Program> const* program = nullptr;
    glsl::ShaderType shader_type = glsl::ShaderType::vertex;

    EnvironmentStateOptimizerCallback(std::shared_ptr<GL3Program> const* program, glsl::ShaderType shader_type);
    bool keeps(EnvironmentState const* state) const override;
    bool merges(EnvironmentState const* first, EnvironmentState const* second) const override;
};
}
