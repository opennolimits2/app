#pragma once

#include "engine/dx11/direct3d11_shader_proxy.hpp"
#include "engine/dx11/shader_reflection.hpp"
#include "engine/shared_resource.hpp"

#include <memory>

namespace engine::dx11 {

template <typename ShaderInterface>
struct Direct3D11Shader : SharedResource {
    ShaderReflection reflection;
    std::shared_ptr<Direct3D11ShaderProxy<ShaderInterface>> proxy;

    explicit Direct3D11Shader(std::shared_ptr<Direct3D11ShaderProxy<ShaderInterface>> shader_proxy);
    ~Direct3D11Shader() override;
};

}
