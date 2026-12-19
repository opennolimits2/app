#include "engine/shader_setup_pass.hpp"

#include "engine/material_shader.hpp"
#include "engine/render_pass.hpp"

namespace engine {
void ShaderSetupPass::set_flags(RenderPass const& pass) {
    state_flags = pass.state_flags;
    pass_flags = pass.pass_flags;
}
}
