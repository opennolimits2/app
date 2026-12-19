#pragma once

#include "engine/dx11/direct3d11.hpp"
#include "engine/index_buffer.hpp"

#include <cstdint>

namespace engine::dx11 {

struct Direct3D11IndexBuffer : IndexBuffer {
    Microsoft::WRL::ComPtr<ID3D11Buffer> buffer;
    std::uint64_t byte_size = 0;

    explicit Direct3D11IndexBuffer(bool pooled);
    ~Direct3D11IndexBuffer() override;
    void lock() override;
    void unlock() override;
    void upload_if_pending() override;

    void upload();
    void release_buffer();
};

}
