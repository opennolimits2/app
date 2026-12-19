#include "engine/dx11/direct3d11_shader_compile_runnable.hpp"

#include "engine/dx11/d3d_compiler.hpp"
#include "engine/dx11/direct3d11_renderer.hpp"
#include "engine/log_function.hpp"
#include "engine/runtime_exception.hpp"

#include <mutex>
#include <utility>

namespace engine::dx11 {

template <typename ShaderInterface>
Direct3D11ShaderCompileRunnable<ShaderInterface>::Direct3D11ShaderCompileRunnable(std::unique_ptr<Direct3D11ShaderCompileRequest> compile_request)
    : request(std::move(compile_request)) {
}

template <>
char const* Direct3D11ShaderCompileRunnable<ID3D11VertexShader>::target_name(HighLevelShaderLanguage target) {
    if (target == HighLevelShaderLanguage::hlsl_4_0) {
        return "vs_4_0";
    }
    if (target == HighLevelShaderLanguage::hlsl_4_1) {
        return "vs_4_1";
    }
    return nullptr;
}

template <>
char const* Direct3D11ShaderCompileRunnable<ID3D11PixelShader>::target_name(HighLevelShaderLanguage target) {
    if (target == HighLevelShaderLanguage::hlsl_4_0) {
        return "ps_4_0";
    }
    if (target == HighLevelShaderLanguage::hlsl_4_1) {
        return "ps_4_1";
    }
    return nullptr;
}

template <>
char const* Direct3D11ShaderCompileRunnable<ID3D11VertexShader>::file_name() {
    return "VertexShader.shader";
}

template <>
char const* Direct3D11ShaderCompileRunnable<ID3D11PixelShader>::file_name() {
    return "PixelShader.shader";
}

template <>
char const* Direct3D11ShaderCompileRunnable<ID3D11VertexShader>::stage_name() {
    return "vertex";
}

template <>
char const* Direct3D11ShaderCompileRunnable<ID3D11PixelShader>::stage_name() {
    return "pixel";
}

template <>
HRESULT Direct3D11ShaderCompileRunnable<ID3D11VertexShader>::create_shader(ID3D11Device* device, ID3DBlob* code, ID3D11VertexShader** created) {
    return device->CreateVertexShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, created);
}

template <>
HRESULT Direct3D11ShaderCompileRunnable<ID3D11PixelShader>::create_shader(ID3D11Device* device, ID3DBlob* code, ID3D11PixelShader** created) {
    return device->CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, created);
}

template <typename ShaderInterface>
void Direct3D11ShaderCompileRunnable<ShaderInterface>::run() {
    auto const& compiler = D3DCompiler::instance();
    auto const flags = request->flags;
    auto const* const target = target_name(request->target);
    if (target == nullptr) {
        throw RuntimeException("invalid shader format", true);
    }
    auto const& source = request->source;
    Microsoft::WRL::ComPtr<ID3DBlob> code;
    Microsoft::WRL::ComPtr<ID3DBlob> messages;
    auto const result = compiler.compile(source.data(), source.size(), file_name(), nullptr, nullptr, request->entry.c_str(), target,
                                         request->compile_flags(), 0, code.GetAddressOf(), messages.GetAddressOf());
    if (result < 0) {
        compiler.log_errors(source, messages.Get());
    } else {
        if ((flags & Direct3D11ShaderCompileRequest::WARNINGS) != 0 && messages != nullptr) {
            compiler.log_warnings(source, messages.Get());
        }
        if ((flags & Direct3D11ShaderCompileRequest::DISASSEMBLY) != 0) {
            compiler.log_disassembly(code.Get());
        }
        if ((flags & Direct3D11ShaderCompileRequest::REFLECTION) != 0) {
            auto const reflected = compiler.reflect(code->GetBufferPointer(), code->GetBufferSize(), IID_PPV_ARGS(reflection.ReleaseAndGetAddressOf()));
            if (reflection == nullptr) {
                log_error("Error at D3DReflect for %s shader: 0x%x (blobsize: %zu)\n", stage_name(), static_cast<unsigned>(reflected),
                          code->GetBufferSize());
            }
        }
    }
    if (code == nullptr) {
        return;
    }
    auto* const device = Direct3D11Renderer::instance()->device.Get();
    HRESULT created = S_OK;
    {
        std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
        created = create_shader(device, code.Get(), shader.ReleaseAndGetAddressOf());
    }
    if (created < 0) {
        log_error("Cannot create %s shader\n", stage_name());
    }
}

template struct Direct3D11ShaderCompileRunnable<ID3D11VertexShader>;
template struct Direct3D11ShaderCompileRunnable<ID3D11PixelShader>;

}
