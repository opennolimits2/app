#include "engine/dx11/direct3d11_render_buffer.hpp"

namespace engine::dx11 {

Direct3D11RenderBuffer::Direct3D11RenderBuffer(PixelFormat buffer_format, BitmapSize const* buffer_size, std::uint8_t buffer_msaa,
                                               D3D11_TEXTURE2D_DESC const& texture_description, ID3D11Texture2D* texture_resource,
                                               ID3D11RenderTargetView* color_view, ID3D11DepthStencilView* depth_view)
    : RenderBuffer(buffer_format, buffer_size, buffer_msaa), texture(texture_resource), render_target_view(color_view), depth_stencil_view(depth_view),
      description(texture_description) {
}

Direct3D11RenderBuffer::~Direct3D11RenderBuffer() = default;

}
