#pragma once

#include "engine/game_object.hpp"
#include "engine/index_slice.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <forward_list>
#include <memory>

namespace engine {
struct IndexBuffer;
struct Shader;
struct VertexBuffer;
struct VertexInputLayout;

struct RenderListNode {
    static constexpr std::uint16_t all_stages = 0xffff;

    std::shared_ptr<VertexInputLayout> entry;
    RenderListNode* next = nullptr;
    std::uint16_t enabled_stages = all_stages;
    IndexSlice triangle_indices;

    RenderListNode() = default;
    RenderListNode(std::shared_ptr<VertexBuffer> const& vertex_buffer, Shader* shader);
    RenderListNode(RenderListNode const&) = delete;
    RenderListNode& operator=(RenderListNode const&) = delete;
    ~RenderListNode();
    void assign_layout(std::shared_ptr<VertexBuffer> const& vertex_buffer, Shader* shader);
    void set_triangle_range(IndexBuffer* buffer, std::int32_t first_index, std::int32_t count);
};
}
