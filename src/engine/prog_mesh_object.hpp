#pragma once

#include "engine/file_path.hpp"
#include "engine/moving_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/render_object_buffer_node.hpp"
#include "engine/render_object.hpp"
#include "engine/view_state.hpp"
#include "engine/prog_mesh_check_scene_callback.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct File;
struct JobState;
struct MeshBase;
struct Model;
struct Node;
struct ProgMeshIndexBuffer;
struct ProgMeshIndexList;
struct ProgMeshObject;
struct Shader;
struct VertexBuffer;

struct ProgMeshFace {
    std::array<std::uint32_t, 3> source_points = {};
    std::array<std::uint16_t, 3> vertices = {};
    bool removed = false;
};

struct ProgMeshSubObject {
    std::unique_ptr<RenderObjectListNode> source;
    MeshBase* mesh = nullptr;
    RenderObjectBufferNode buffer_node;
    std::vector<ProgMeshFace> faces;
    std::vector<std::uint32_t> source_points;
    std::int32_t last_face = 0;
    std::uint16_t base_vertex = 0;
    IntrusivePointer<RefObject> material;

    ProgMeshSubObject(RefObject* new_material, MeshBase* new_mesh);
    ~ProgMeshSubObject();

    void index_faces();
};

struct ProgMeshVertexChange {
    ProgMeshSubObject* sub_object = nullptr;
    std::int32_t face = 0;
    std::int32_t corner = 0;
    std::uint16_t previous_vertex = 0;
    std::uint16_t collapsed_vertex = 0;
};

struct ProgMeshFaceRemoval {
    ProgMeshSubObject* sub_object = nullptr;
    std::int32_t face = 0;
};

struct ProgMeshCollapse {
    std::vector<ProgMeshVertexChange> vertex_changes;
    std::vector<ProgMeshFaceRemoval> face_removals;

    void add_face_removal(ProgMeshSubObject* sub_object, std::int32_t face);
    void add_vertex_change(ProgMeshSubObject* sub_object, std::int32_t face, std::int32_t corner, std::uint16_t collapsed_vertex);
};

struct ProgMeshDistanceLevel {
    std::int32_t level = 0;
    float distance = 0;
    float levels_per_distance = 0;
};

std::int32_t render_view_counter();
std::int32_t index_of_sub_object(ProgMeshObject const& mesh, ProgMeshSubObject* sub_object);

struct ProgMeshGroup {
    ProgMeshObject* object = nullptr;
    MeshBase* mesh = nullptr;
    std::vector<ProgMeshSubObject*> sub_objects;
};

struct ProgMeshObject : MovingObject {
    ProgMeshObject(ShaderFlag const* shader_flags, GameObjectFlag const* construction_flags);
    ~ProgMeshObject() override;

    std::vector<std::unique_ptr<ProgMeshGroup>> groups;
    std::vector<std::unique_ptr<ProgMeshSubObject>> sub_objects;
    std::vector<std::unique_ptr<ProgMeshCollapse>> collapses;
    RenderObjectBufferNodeOwner buffer_nodes;
    std::vector<std::int32_t> collapse_table;
    std::array<std::vector<std::unique_ptr<ProgMeshIndexList>>, 6> index_lists;
    std::array<std::int32_t, 6> index_counts;
    std::array<std::vector<std::unique_ptr<ProgMeshIndexBuffer>>, 6> render_lists;
    std::array<float, 6> render_list_distances;
    std::int32_t discrete_render_list_count = 0;
    std::int32_t level = 0;
    std::int32_t vertex_count = 0;
    std::int32_t face_count = 0;
    std::int32_t distance_level_count = 0;
    std::array<ProgMeshDistanceLevel, 5> distance_levels;
    ShaderFlag creation_shader_flags{};
    std::int32_t level_of_detail_frame = 0;
    bool loaded = false;
    bool level_of_detail_enabled = false;
    bool discrete_levels = false;

    bool load(JobState* job_state, File* file, ProgMeshCheckSceneCallback* callback);
    IntrusivePointer<RefObject> create_node_object();
    void set_level(std::int32_t target);
    void reset_distance_levels();
    void set_discrete_levels(bool discrete);
    std::int32_t find_sub_object(ProgMeshSubObject* sub_object, std::int32_t* group_index) const;
    void add_distance_level(std::int32_t new_level, float distance);
    void reorder_faces();
    void build_collapse_table(std::vector<std::int32_t>& table) const;
    void build_index_lists(std::vector<std::unique_ptr<ProgMeshIndexList>>& lists, std::int32_t* index_count);
    std::int32_t level_at(ViewState const& view, Vector3<float> const& position) const;
    void update_level_of_detail(ViewState const& view);
    std::int32_t level_for_relative_collapse(double relative_collapse) const;
    bool write(JobState* job_state, File* file);
    void build_from_model(JobState* job_state, Model* source_model);
    void add_collapse(std::unique_ptr<ProgMeshCollapse> collapse);
    ProgMeshGroup* append_group(MeshBase* mesh);
    void collect_triangles(ProgMeshGroup* group, MeshBase* mesh);
    std::int32_t nearest_index_list(std::int32_t target_level) const;
    void advance_index_list_level(std::int32_t selected, std::int32_t from_level, std::int32_t to_level);
    void retreat_index_list_level(std::int32_t selected, std::int32_t from_level, std::int32_t to_level);
    std::int32_t index_of_sub_object(ProgMeshSubObject* sub_object) const;
    ProgMeshSubObject* checked_sub_object(std::uint32_t group_value, std::uint32_t sub_value) const;
    void build_index_buffers(std::vector<std::unique_ptr<ProgMeshIndexBuffer>>& buffers) const;

private:
    static bool unsigned_lower(std::int32_t left, std::int32_t right);
    static std::int32_t packed_pair(std::uint16_t low, std::uint16_t high);
};

}
