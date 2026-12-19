#pragma once

#include "engine/dx11/direct3d11.hpp"
#include "engine/shared_resource.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace engine::dx11 {

struct SharedDirect3D11Blob : SharedResource {
    std::vector<std::uint8_t> bytes;

    explicit SharedDirect3D11Blob(ID3DBlob* blob);
    ~SharedDirect3D11Blob() override;

    static std::shared_ptr<SharedDirect3D11Blob> dummy_vertex_shader(std::uint32_t attribute_mask);
};

}
