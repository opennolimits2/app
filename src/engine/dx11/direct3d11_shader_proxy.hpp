#pragma once

#include "engine/dx11/direct3d11.hpp"
#include "engine/dx11/direct3d11_shader_compile_runnable.hpp"
#include "engine/dx11/direct3d11_shader_proxy_base.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <string>

namespace engine::dx11 {

template <typename ShaderInterface>
struct Direct3D11ShaderProxy : Direct3D11ShaderProxyBase {
    Microsoft::WRL::ComPtr<ShaderInterface> shader;
    IntrusivePointer<Direct3D11ShaderCompileRunnable<ShaderInterface>> job;

    Direct3D11ShaderProxy(std::string const& source, std::uint32_t flags, HighLevelShaderLanguage target, char const* entry);
    ~Direct3D11ShaderProxy() override;

    void submit();
    void join();
    ShaderInterface* acquire();
    ID3D11ShaderReflection* acquire_reflection();
};

}
