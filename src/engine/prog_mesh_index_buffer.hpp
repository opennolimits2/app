#pragma once

#include "engine/index_slice.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct IndexBuffer;
struct ProgMeshSubObject;
struct Shader;
struct VertexBuffer;
struct VertexInputLayout;

struct ProgMeshIndexBuffer {
    std::shared_ptr<VertexInputLayout> layout;
    IndexSlice index_slice;
    std::shared_ptr<IndexBuffer> owner;

    ProgMeshIndexBuffer(std::shared_ptr<Shader> const& shader, std::shared_ptr<VertexBuffer> const& vertex_buffer, ProgMeshSubObject const& sub_object);
    ProgMeshIndexBuffer(ProgMeshIndexBuffer const&) = delete;
    ProgMeshIndexBuffer& operator=(ProgMeshIndexBuffer const&) = delete;
    ~ProgMeshIndexBuffer();
};


}
