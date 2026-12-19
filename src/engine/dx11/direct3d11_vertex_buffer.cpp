#include "engine/dx11/direct3d11_vertex_buffer.hpp"

#include "engine/dx11/direct3d11_renderer.hpp"
#include "engine/dx11/direct3d11_result.hpp"
#include "engine/flags.hpp"
#include "engine/renderer_context_lock.hpp"

#include <algorithm>
#include <cstring>
#include <mutex>

namespace engine::dx11 {

Direct3D11VertexBuffer::Direct3D11VertexBuffer(VertexFormat const* source_format, VertexBufferUsage const* usage_flags)
    : VertexBuffer(source_format, usage_flags) {
}

Direct3D11VertexBuffer::~Direct3D11VertexBuffer() {
    release_buffer();
}

void Direct3D11VertexBuffer::release_buffer() {
    auto* const renderer = Direct3D11Renderer::instance();
    if (renderer == nullptr) {
        return;
    }
    RendererContextLock const context_lock(renderer);
    if (buffer == nullptr) {
        return;
    }
    renderer->unbind_vertex_buffer(buffer.Get());
    buffer.Reset();
    set_memory_size(0);
}

void Direct3D11VertexBuffer::upload() {
    if (!upload_pending) {
        return;
    }
    auto* const renderer = Direct3D11Renderer::instance();
    auto* const device = renderer->device.Get();
    upload_pending = false;
    auto const size = static_cast<std::uint64_t>(static_cast<std::int64_t>(vertex_count)) * stride;
    auto update = true;
    if (buffer == nullptr) {
        if (size == 0) {
            if (!vertices.empty() && !has_flag(usage, VertexBufferUsage::retain_vertices)) {
                vertices = {};
            }
            return;
        }
        D3D11_BUFFER_DESC const description = {
            .ByteWidth = static_cast<UINT>(size),
            .Usage = D3D11_USAGE_DEFAULT,
            .BindFlags = D3D11_BIND_VERTEX_BUFFER,
            .CPUAccessFlags = 0,
            .MiscFlags = 0,
            .StructureByteStride = 0,
        };
        D3D11_SUBRESOURCE_DATA const data = {.pSysMem = vertices.data(), .SysMemPitch = 0, .SysMemSlicePitch = 0};
        update = vertices.empty();
        set_memory_size(size);
        HRESULT result = S_OK;
        {
            std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
            result = device->CreateBuffer(&description, update ? nullptr : &data, buffer.GetAddressOf());
        }
        Direct3D11Result::check(device, result, "Failed to create vertex buffer");
    }
    if (size != 0 && !vertices.empty() && update) {
        D3D11_BOX const box = {.left = 0, .top = 0, .front = 0, .right = static_cast<UINT>(size), .bottom = 1, .back = 1};
        renderer->device_context->UpdateSubresource(buffer.Get(), 0, &box, vertices.data(), 0, 0);
    }
    if (!vertices.empty() && !has_flag(usage, VertexBufferUsage::retain_vertices)) {
        vertices = {};
    }
}

void Direct3D11VertexBuffer::commit_vertices(RendererContext*, VertexBufferWriter* writer) {
    lock_flags &= static_cast<std::uint8_t>(~LOCKED_FLAG);
    writer->locked_vertices = nullptr;
    writer->locked_vertex_count = 0;
    writer->stride = 0;
    upload_pending = true;
    if ((lock_flags & RESIZED_FLAG) == 0) {
        return;
    }
    if (buffer != nullptr) {
        release_buffer();
    }
    lock_flags &= static_cast<std::uint8_t>(~RESIZED_FLAG);
}

VertexBufferWriter Direct3D11VertexBuffer::open_writer(RendererContext*, VertexWriterMode const* mode, std::int32_t total_count) {
    VertexBufferWriter writer;
    auto* const renderer = Direct3D11Renderer::instance();
    auto* const device = renderer->device.Get();
    auto* const device_context = renderer->device_context.Get();
    auto const open_mode = *mode;
    auto const resize = has_flag(open_mode, VertexWriterMode::resize);
    auto const discard = has_flag(open_mode, VertexWriterMode::discard);
    lock_flags |= LOCKED_FLAG;
    if (!has_flag(usage, VertexBufferUsage::retain_vertices) && vertices.empty()) {
        auto count = vertex_count;
        if (resize && total_count != count) {
            count = total_count;
            lock_flags |= RESIZED_FLAG;
        }
        if (static_cast<std::uint64_t>(stride) * static_cast<std::uint64_t>(static_cast<std::int64_t>(count)) != 0) {
            vertices.resize(static_cast<std::size_t>(static_cast<std::int64_t>(count) * stride));
        }
        if (!discard && buffer != nullptr) {
            auto const kept = std::min(count, vertex_count);
            auto const size = static_cast<std::size_t>(static_cast<std::int64_t>(kept) * stride);
            if (size != 0) {
                Microsoft::WRL::ComPtr<ID3D11Buffer> staging;
                D3D11_BUFFER_DESC const description = {
                    .ByteWidth = static_cast<UINT>(size),
                    .Usage = D3D11_USAGE_STAGING,
                    .BindFlags = 0,
                    .CPUAccessFlags = D3D11_CPU_ACCESS_READ,
                    .MiscFlags = 0,
                    .StructureByteStride = 0,
                };
                HRESULT result = S_OK;
                {
                    std::scoped_lock const creation_lock(Direct3D11Renderer::creation_mutex());
                    result = device->CreateBuffer(&description, nullptr, staging.GetAddressOf());
                }
                Direct3D11Result::check(device, result, "Failed to create staging vertex buffer");
                D3D11_BOX const box = {.left = 0, .top = 0, .front = 0, .right = static_cast<UINT>(size), .bottom = 1, .back = 1};
                device_context->CopySubresourceRegion(staging.Get(), 0, 0, 0, 0, buffer.Get(), 0, &box);
                D3D11_MAPPED_SUBRESOURCE mapped = {};
                Direct3D11Result::check(device, device_context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped), "Failed to map staging vertex buffer");
                std::memcpy(vertices.data(), mapped.pData, size);
                device_context->Unmap(staging.Get(), 0);
            }
        }
        vertex_count = count;
    } else if (resize && total_count != vertex_count) {
        resize_storage(total_count, discard);
        release_buffer();
        lock_flags |= RESIZED_FLAG;
    }
    writer.fill(vertices.data(), &format, stride, vertex_count, array_offsets.data());
    return writer;
}

}
