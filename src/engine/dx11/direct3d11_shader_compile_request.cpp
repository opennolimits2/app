#include "engine/dx11/direct3d11_shader_compile_request.hpp"

namespace engine::dx11 {

UINT Direct3D11ShaderCompileRequest::compile_flags() const {
    UINT result = 0;
    if ((flags & DEBUG) != 0) {
        result = D3DCOMPILE_SKIP_OPTIMIZATION;
    } else if ((flags & NO_OPTIMIZATION) == 0) {
        result = D3DCOMPILE_OPTIMIZATION_LEVEL3;
    }
    if ((flags & STRICTNESS) != 0) {
        result |= D3DCOMPILE_ENABLE_STRICTNESS;
    }
    if ((flags & IEEE_STRICTNESS) != 0) {
        result |= D3DCOMPILE_IEEE_STRICTNESS;
    }
    return result;
}

}
