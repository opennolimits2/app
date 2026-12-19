#pragma once

#include "engine/dx11/direct3d11.hpp"
#include "engine/frame_buffer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine::dx11 {

struct Direct3D11FrameBuffer : FrameBuffer {
    static constexpr std::size_t COLOR_ATTACHMENT_COUNT = 5;

    std::int32_t depth_bits = 0;
    std::int32_t stencil_bits = 0;
    bool views_valid = false;
    std::array<Microsoft::WRL::ComPtr<ID3D11RenderTargetView>, COLOR_ATTACHMENT_COUNT> render_target_views;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilView> depth_stencil_view;

    explicit Direct3D11FrameBuffer(FrameBufferUsage usage);
    ~Direct3D11FrameBuffer() override;
    void begin_modify() override;
    void attach_color_texture(RendererContext* context, std::shared_ptr<Texture> const* texture, std::int32_t index) override;
    void attach_color_render_buffer(RendererContext* context, std::shared_ptr<RenderBuffer> const* render_buffer, std::int32_t index) override;
    void attach_depth_texture(RendererContext* context, std::shared_ptr<Texture> const* texture) override;
    void attach_depth_render_buffer(RendererContext* context, std::shared_ptr<RenderBuffer> const* render_buffer) override;
    FrameBufferStatus check_status(RendererContext* context, bool report) override;
    void end_modify(RendererContext* context) override;
    Direct3D11FrameBuffer* unused_slot_twelve() override;
    Direct3D11FrameBuffer* unused_slot_thirteen() override;

    void clear_attachments_per_frame(std::int32_t frame);
    void discard_attachments(bool color, bool depth_stencil);
    ID3D11Resource* attachment_resource(std::size_t index, std::int32_t frame, bool* changed) const;
};

}
