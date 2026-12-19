#pragma once

#include "engine/bone_matrix.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/moving_mesh_object_box_cache.hpp"
#include "engine/moving_object.hpp"
#include "engine/node.hpp"
#include "engine/oriented_bounding_box.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

struct DynamicDraw;
struct MeshBase;
struct RenderObject;
enum class SceneQueryMode : std::int32_t;

struct MovingMeshObject : MovingObject {
    MovingMeshObject(GameObjectFlag const* construction_flags, Model* new_model, MovingObject* new_parent);
    ~MovingMeshObject() override;
    void shrink_to_fit() override;
    void draw_bounding_box(DynamicDraw* draw, DebugDrawFlag const* mode) override;
    void compute_local_bounding_box(OrientedBoundingBox* result) const override;
    bool trace_collision(MeshBase* collision, Vector3<float> const* origin, Vector3<float> const* direction, SceneQueryMode const* trace_flags,
                         float* maximum_distance, Vector3<float>* hit_position, Plane<float>* hit_plane, std::int32_t* hit_index) override;
    bool set_animation_time(double new_time) override;
    void const* identifier() const override;
    void set_local_frame(Matrix4x3rm<float> const* matrix) override;

    IntrusivePointer<Node> mesh_node;
    OrientedBoundingBox mesh_bounding_box = {};
    Matrix4x3rm<float> applied_node_world = {};
    float minimum_visible_distance = 0;
    float maximum_visible_distance = 0;
    std::vector<BoneMatrix> bone_matrices;
    double time = 0;
    IntrusivePointer<MovingMeshObjectBoxCache> box_cache;

    void set_node(Node* node, MovingMeshObjectBoxCache* new_box_cache);
    bool trace_skinned_triangle(std::int32_t const* triangle_vertices, std::int32_t triangle_index, Vector3<float> const* origin,
                                Vector3<float> const* direction, float* maximum_distance, Vector3<float>* hit_position, Plane<float>* hit_plane,
                                std::int32_t* hit_index);
    bool trace_bone_part(std::uint64_t part_index, Vector3<float> const* origin, Vector3<float> const* direction, SceneQueryMode const* trace_flags,
                         float* maximum_distance, Vector3<float>* hit_position, Plane<float>* hit_plane, std::int32_t* hit_index);
    bool outside_visible_distance(ViewState const& view, GameObject const& reference) const;
};

void set_distance_fade(GameObject* node, bool recursive, float begin, float end);
bool build_bone_matrices(std::vector<BoneMatrix>& bone_matrices, MeshBase* mesh, NodeCache* node_cache, double time);

}
