#include "engine/dx11/direct3d11_render_program.hpp"

namespace engine::dx11 {

bool Direct3D11RenderProgram::equals(NativeDrawProgram const& other) const {
    auto const* const program = dynamic_cast<Direct3D11RenderProgram const*>(&other);
    if (program == nullptr) {
        return false;
    }
    return depth_function == program->depth_function && instanced == program->instanced && samplers == program->samplers &&
           blend_state == program->blend_state && input_layout == program->input_layout && vertex_shader == program->vertex_shader &&
           pixel_shader == program->pixel_shader && state_matrix_request == program->state_matrix_request &&
           state_constants == program->state_constants && object_matrix_request == program->object_matrix_request && stages == program->stages;
}

}
