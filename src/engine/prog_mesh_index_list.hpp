#pragma once

#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct ProgMeshSubObject;
struct Shader;
struct VertexBuffer;
struct VertexInputLayout;

struct ProgMeshIndexList {
    std::shared_ptr<VertexInputLayout> layout;
    std::vector<std::uint16_t> indices;
    std::int32_t index_count = 0;

    ProgMeshIndexList(std::shared_ptr<Shader> const& shader, std::shared_ptr<VertexBuffer> const& vertex_buffer, ProgMeshSubObject const& sub_object);
    ProgMeshIndexList(ProgMeshIndexList const&) = delete;
    ProgMeshIndexList& operator=(ProgMeshIndexList const&) = delete;
};

}
