#pragma once

#include "engine/game_object.hpp"
#include "engine/index_slice.hpp"
#include "engine/matrix.hpp"
#include "engine/shader_flag.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <forward_list>
#include <memory>
#include <vector>

namespace engine {

struct DynamicDraw;
struct EntityParameters;
struct IndexBuffer;
struct JobState;
struct MeshBase;
struct Model;
struct MovingMeshObject;
struct Shader;
struct VertexBuffer;
struct VertexInputLayout;

struct RenderObjectListBoneSlot {
    std::int32_t bone;
    std::int32_t slot;
};

struct RenderObjectListNode {
    std::uint16_t enabled_stages = 0;
    bool has_depth_pass = false;
    std::shared_ptr<VertexInputLayout> entry;
    IndexSlice triangle_indices;
    IndexSlice strip_indices;
    std::uint64_t bone_count = 0;
    std::vector<RenderObjectListBoneSlot> bone_slots;

    RenderObjectListNode(std::shared_ptr<VertexBuffer> const& vertex_buffer, Shader* shader);
    RenderObjectListNode(RenderObjectListNode const&) = delete;
    RenderObjectListNode& operator=(RenderObjectListNode const&) = delete;
    void assign_layout(std::shared_ptr<VertexBuffer> const& vertex_buffer, Shader* shader);
    void set_triangle_range(IndexBuffer* buffer, std::int32_t first_index, std::int32_t count);
    void set_strip_range(IndexBuffer* buffer, std::int32_t first_index, std::int32_t count);
    void assign_bone_table(std::vector<std::int32_t> const& bone_table);
    void submit(EntityParameters* parameters, std::uint32_t type) const;
    void submit_with_bones(MovingMeshObject const* owner, std::uint32_t maximum_bone_count, std::uint32_t type) const;
};

struct RenderObjectBufferNode;

using RenderObjectBufferNodeOwner = std::unique_ptr<RenderObjectBufferNode>;

void release_render_object_buffer_nodes(RenderObjectBufferNodeOwner& head);

struct LevelOfDetail {
    float distance = 0;
    float fade_distance = 0;
};

struct RenderObject : GameObject {
    explicit RenderObject(GameObjectFlag const& initial_flags);
    ~RenderObject() override;

    std::uint8_t level_of_detail_count = 0;
    std::uint8_t level_of_detail_limit = 0;
    std::int32_t bone_count = 0;
    std::array<LevelOfDetail, 6> levels_of_detail;
    std::array<std::forward_list<RenderObjectListNode>, 6> level_lists;
    RenderObjectBufferNodeOwner buffer_nodes;

    bool draw_debug_bounds(ViewState const* view, std::int32_t plane_mask, DebugDrawFlag const* mode, DynamicDraw* draw) override;
    std::int32_t select_level_of_detail_at(ViewState const& view, Vector3<float> const& position) const;
    std::int32_t select_level_of_detail(ViewState const& view) const override;
    bool construct_from_mesh(JobState* job, ShaderFlag* construction_flags, Model* model, MeshBase* mesh, Matrix4x3rm<float> const* transform);
    void reset_level_lists();
    void render_for_owner(ViewState const* view, std::int32_t level_of_detail, MovingMeshObject* owner) const;
    void render(ViewState const* view, std::int32_t level_of_detail) override;
    void build_levels(JobState* job, ShaderFlag const* construction_flags, Model* model, MeshBase* mesh, Matrix4x3rm<float> const* transform);
    bool construct_from_model(JobState* job, ShaderFlag* shader_flags, std::int32_t const* mirrored, Model* model,
                              Matrix4x3rm<float> const* parent_transform);

private:
    static void add_unique_material(std::vector<IntrusivePointer<RefObject>>& materials, RefObject* material);
    static std::size_t find_render_state(std::vector<std::shared_ptr<Shader>> const& render_states, Shader const* shader);
};

}
