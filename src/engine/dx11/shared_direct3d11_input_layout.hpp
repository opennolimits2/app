#pragma once

#include "engine/dx11/direct3d11.hpp"
#include "engine/dx11/shared_direct3d11_blob.hpp"
#include "engine/shared_resource.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct VertexBufferBindSetup;
struct VertexFormat;
}

namespace engine::dx11 {

struct SharedDirect3D11InputLayout : SharedResource {
    static constexpr std::size_t MAX_ELEMENTS = 0x24;

    Microsoft::WRL::ComPtr<ID3D11InputLayout> layout;
    std::shared_ptr<SharedDirect3D11Blob> signature;

    SharedDirect3D11InputLayout(ID3D11InputLayout* input_layout, std::shared_ptr<SharedDirect3D11Blob> shader_signature);
    ~SharedDirect3D11InputLayout() override;

    static std::shared_ptr<SharedDirect3D11InputLayout> obtain(std::vector<D3D11_INPUT_ELEMENT_DESC> const& elements,
                                                               std::shared_ptr<SharedDirect3D11Blob> const& shader_signature);
    static std::shared_ptr<SharedDirect3D11InputLayout> for_bind_setup(VertexBufferBindSetup const& bind_setup, VertexFormat const& format,
                                                                       std::uint32_t attribute_mask);
    static D3D11_INPUT_ELEMENT_DESC attribute_element(std::uint32_t attribute, DXGI_FORMAT format, UINT slot, UINT offset);
};

}
