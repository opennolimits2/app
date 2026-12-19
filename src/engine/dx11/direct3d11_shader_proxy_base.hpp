#pragma once

#include "engine/dx11/direct3d11.hpp"
#include "engine/dx11/direct3d11_shader_compile_request.hpp"
#include "engine/shared_resource.hpp"

#include <memory>

namespace engine::dx11 {

struct Direct3D11ShaderProxyBase : SharedResource {
    Microsoft::WRL::ComPtr<ID3D11ShaderReflection> reflection;
    std::unique_ptr<Direct3D11ShaderCompileRequest> request;

    ~Direct3D11ShaderProxyBase() override;
};

}
