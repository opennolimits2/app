#include "engine/dx11/direct3d11_shader.hpp"

#include <utility>

namespace engine::dx11 {

template <typename ShaderInterface>
Direct3D11Shader<ShaderInterface>::Direct3D11Shader(std::shared_ptr<Direct3D11ShaderProxy<ShaderInterface>> shader_proxy) : proxy(std::move(shader_proxy)) {
}

template <typename ShaderInterface>
Direct3D11Shader<ShaderInterface>::~Direct3D11Shader() = default;

template struct Direct3D11Shader<ID3D11VertexShader>;
template struct Direct3D11Shader<ID3D11PixelShader>;

}
