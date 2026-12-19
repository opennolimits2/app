#pragma once

#include "engine/background_job.hpp"
#include "engine/dx11/direct3d11.hpp"
#include "engine/dx11/direct3d11_shader_compile_request.hpp"

#include <memory>

namespace engine::dx11 {

template <typename ShaderInterface>
struct Direct3D11ShaderCompileRunnable : BackgroundJob {
    std::unique_ptr<Direct3D11ShaderCompileRequest> request;
    Microsoft::WRL::ComPtr<ShaderInterface> shader;
    Microsoft::WRL::ComPtr<ID3D11ShaderReflection> reflection;

    explicit Direct3D11ShaderCompileRunnable(std::unique_ptr<Direct3D11ShaderCompileRequest> compile_request);
    void run() override;

    static char const* target_name(HighLevelShaderLanguage target);
    static char const* file_name();
    static char const* stage_name();
    static HRESULT create_shader(ID3D11Device* device, ID3DBlob* code, ShaderInterface** created);
};

}
