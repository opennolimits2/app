#pragma once

#include "engine/index_list.hpp"
#include "engine/index_slice.hpp"

#include <cstdint>

namespace engine {

struct EntityParameters;
struct GameObject;
struct RenderQueue;
struct RendererContext;
struct PoolBlockBudget;
struct Shader;
struct TransparentBatch;
struct VertexInputLayout;

void submit_index_slice(VertexInputLayout* layout, IndexSlice const* slice, EntityParameters* parameters, std::uint32_t type);
void submit_index_list(VertexInputLayout* layout, IndexList const* list, EntityParameters* parameters, std::uint32_t type);
void submit_strip_slice(VertexInputLayout* layout, IndexSlice const* slice, EntityParameters* parameters, std::uint32_t type);
void finish_object_render();
void set_current_render_object(GameObject* object);

void submit_index_indices(Shader* shader, VertexInputLayout* layout, EntityParameters* parameters, std::uint16_t const* indices,
                          std::uint32_t count);
void submit_pool_block(TransparentBatch* batch, PoolBlockBudget* budget);
void flush_pending_shaders(RendererContext* context);
inline std::uint32_t flushed_batch_count = 0;

}
