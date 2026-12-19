#include "engine/dx11/direct3d11_index_buffer.hpp"

#include "engine/dx11/direct3d11_renderer.hpp"
#include "engine/dx11/direct3d11_result.hpp"
#include "engine/renderer_context_lock.hpp"

#include <mutex>

namespace engine::dx11 {

Direct3D11IndexBuffer::Direct3D11IndexBuffer(bool pooled) : IndexBuffer(pooled) {
}

Direct3D11IndexBuffer::~Direct3D11IndexBuffer() {
    release_buffer();
}

void Direct3D11IndexBuffer::lock() {
    locked = true;
}

void Direct3D11IndexBuffer::unlock() {
    if (!locked) {
        return;
    }
    auto const size = static_cast<std::uint64_t>(static_cast<std::int64_t>(count) * 2);
    if (buffer == nullptr || size != byte_size) {
        release_buffer();
        byte_size = size;
    }
    upload_pending = true;
    locked = false;
}

void Direct3D11IndexBuffer::upload_if_pending() {
    if (!upload_pending) {
        return;
    }
    upload();
}

void Direct3D11IndexBuffer::upload() {
    auto* const renderer = Direct3D11Renderer::instance();
    auto* const device = renderer->device.Get();
    auto update = true;
    if (buffer == nullptr && byte_size != 0) {
        D3D11_BUFFER_DESC const description = {
            .ByteWidth = static_cast<UINT>(byte_size),
            .Usage = D3D11_USAGE_DEFAULT,
            .BindFlags = D3D11_BIND_INDEX_BUFFER,
            .CPUAccessFlags = 0,
            .MiscFlags = 0,
            .StructureByteStride = 0,
        };
        D3D11_SUBRESOURCE_DATA const data = {.pSysMem = indices.data(), .SysMemPitch = 0, .SysMemSlicePitch = 0};
        update = indices.empty();
        account_uploaded_size(static_cast<std::int64_t>(byte_size));
        HRESULT result = S_OK;
        {
            std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
            result = device->CreateBuffer(&description, update ? nullptr : &data, buffer.GetAddressOf());
        }
        Direct3D11Result::check(device, result, "Failed to create index buffer");
    }
    if (buffer != nullptr && byte_size != 0 && !indices.empty() && update) {
        D3D11_BOX const box = {.left = 0, .top = 0, .front = 0, .right = static_cast<UINT>(byte_size), .bottom = 1, .back = 1};
        renderer->device_context->UpdateSubresource(buffer.Get(), 0, &box, indices.data(), 0, 0);
    }
    upload_pending = false;
}

void Direct3D11IndexBuffer::release_buffer() {
    auto* const renderer = Direct3D11Renderer::instance();
    if (renderer == nullptr || buffer == nullptr) {
        return;
    }
    RendererContextLock const context_lock(renderer);
    renderer->unbind_index_buffer(buffer.Get());
    buffer.Reset();
    account_uploaded_size(0);
}

}
