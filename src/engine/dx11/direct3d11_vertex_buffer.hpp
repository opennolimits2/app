#pragma once

#include "engine/dx11/direct3d11.hpp"
#include "engine/vertex_buffer.hpp"

#include <cstdint>

namespace engine::dx11 {

struct Direct3D11VertexBuffer : VertexBuffer {
    static constexpr std::uint8_t LOCKED_FLAG = 0x1;
    static constexpr std::uint8_t RESIZED_FLAG = 0x2;

    Microsoft::WRL::ComPtr<ID3D11Buffer> buffer;

    Direct3D11VertexBuffer(VertexFormat const* source_format, VertexBufferUsage const* usage_flags);
    ~Direct3D11VertexBuffer() override;
    void upload() override;
    void commit_vertices(RendererContext* context, VertexBufferWriter* writer) override;
    VertexBufferWriter open_writer(RendererContext* context, VertexWriterMode const* mode, std::int32_t total_count) override;

    void release_buffer();
};

}
