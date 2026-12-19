#pragma once

#include "engine/dx11/direct3d11.hpp"
#include "engine/render_buffer.hpp"

#include <cstdint>

namespace engine::dx11 {

struct Direct3D11RenderBuffer : RenderBuffer {
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> render_target_view;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilView> depth_stencil_view;
    D3D11_TEXTURE2D_DESC description = {};
    std::int32_t frame_identifier = 0;

    Direct3D11RenderBuffer(PixelFormat buffer_format, BitmapSize const* buffer_size, std::uint8_t buffer_msaa, D3D11_TEXTURE2D_DESC const& texture_description,
                           ID3D11Texture2D* texture_resource, ID3D11RenderTargetView* color_view, ID3D11DepthStencilView* depth_view);
    ~Direct3D11RenderBuffer() override;
};

}
