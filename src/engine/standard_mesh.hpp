#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/collision_mesh.hpp"
#include "engine/face_list.hpp"
#include "engine/flags.hpp"
#include "engine/foot_step_material_mask.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/ref_object.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_face_list.hpp"
#include "engine/tangent_space.hpp"
#include "engine/vertex.hpp"
#include "engine/vertex_quad_frame.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct FilePath;
struct JobState;

struct EditableMesh;
struct MeshBase;
struct StandardMesh;

struct AxisAlignedBoundingBox;
struct CollisionBox;
struct Frustum;
struct Node;
struct OrientedBoundingBox;
struct AlignedSweep;
struct SceneQuery;

struct MeshPart {
    std::string name;
    Matrix4x3rm<float> transform = Matrix4x3rm<float>::identity();
    Node* bone_node = nullptr;
    std::int32_t bone_index = 0;
    AxisAlignedBoundingBox bounds = {};
};

struct SkinningInfluence {
    std::int32_t bone = -1;
    float weight = 0;
};

struct VertexSkinning {
    std::array<SkinningInfluence, 4> influences;

    std::int32_t influence_count() const;
    void sort_by_weight();
    bool influences_part(std::uint64_t part_index) const;
};

enum class MeshAttributeType : std::uint8_t {
    none = 0,
    packed_color = 1,
    float1 = 2,
    float2 = 3,
    float3 = 4,
    float4 = 5,
};

constexpr bool valid_mesh_attribute_type(MeshAttributeType type) {
    return type >= MeshAttributeType::packed_color && type <= MeshAttributeType::float4;
}

constexpr std::size_t mesh_attribute_float_count(MeshAttributeType type) {
    return static_cast<std::size_t>(type) - 1;
}

constexpr std::size_t mesh_attribute_element_size(MeshAttributeType type) {
    return type == MeshAttributeType::packed_color ? sizeof(std::uint32_t) : mesh_attribute_float_count(type) * sizeof(float);
}

enum class MeshInvalidationFlag : std::uint16_t {
    geometry = 0x1,
    faces = 0x20,
    materials = 0x40,
};

}

template <>
inline constexpr bool is_flag_enum<engine::MeshInvalidationFlag> = true;

namespace engine {

struct MeshBase : RefObject {
    MeshBase();
    ~MeshBase() override;
    virtual StandardMesh* as_standard_mesh();
    virtual EditableMesh* as_editable_mesh();
    virtual std::int32_t get_vertex_count() const = 0;
    virtual void get_vertex(std::int32_t index, Vertex* result) const = 0;
    virtual void get_vertex_position(std::int32_t index, Vector3<float>* result) const;
    virtual bool set_vertex_position(std::int32_t index, Vector3<float> const* position);
    virtual bool get_vertex_attribute(MeshAttributeType type, std::int32_t attribute, std::int32_t index, void* output) const;
    virtual bool set_vertex_attribute(MeshAttributeType type, std::int32_t attribute, std::int32_t index, void const* input);
    virtual Vector3<float> const* tangent(std::int32_t index, TangentSpaceCache& cache) const;
    virtual Vector3<float> const* binormal(std::int32_t index, TangentSpaceCache& cache) const;
    virtual void transform_vertices(Matrix4x3rm<float> const* position_matrix, Matrix4x3rm<float> const* normal_matrix);
    virtual void reorder_vertices_by_first_use();
    virtual FootStepMaterialMask triangle_foot_step_material_mask(std::int32_t index) const;
    virtual FaceList* node_container() const = 0;

    std::uint8_t mesh_flags = 0;
    bool bounds_dirty = true;
    bool alpha_masks_dirty = true;
    std::string name;
    CollisionTree collision_tree;
    std::vector<VertexSkinning> skinning_weights;
    std::int32_t skinning_weight_count = 0;
    std::vector<MeshPart> parts;
    std::int32_t part_count = 0;

    void invalidate(MeshInvalidationFlag flags);
    void set_name(std::string const& value);
    void set_name_text(char const* value);
    AxisAlignedBoundingBox const* bounds(JobState& job, FilePath& path);
    void compute_bounding_box(OrientedBoundingBox* box, Matrix4x3rm<float> const* transform);
    void prepare(JobState* job, void* model_list);
    void copy_to(MeshBase* destination) const;
    void compute_axis_aligned_bounding_box(AxisAlignedBoundingBox* box, Matrix4x3rm<float> const* transform);
    void bake_node_transform(Node* node, bool relative_to_parent, Matrix4x3rm<float> const* pre_transform);
    void resize_parts(std::int32_t count, std::int32_t keep_existing);
    void resize_skinning_weights(std::int32_t count, std::int32_t keep_existing);
    std::uint32_t query_collision(Matrix4x3rm<float> const* world, CollisionBox const* box, Vector3<float> const* direction, SceneQuery* query);
    std::uint32_t query_aligned_collision(Matrix4x3rm<float> const* world, AlignedSweep const* sweep, SceneQuery* query);
    bool trace_ray(Vector3<float> const* origin, Vector3<float> const* direction, SceneQueryMode const* flags);
    bool trace_ray_hit(Vector3<float> const* origin, Vector3<float> const* direction, SceneQueryMode const* trace_flags, float* maximum_distance,
                       Vector3<float>* hit_position, Plane<float>* hit_plane, std::int32_t* hit_index);
    bool overlaps_frustum(Frustum const* frustum) const;
    bool overlaps_box(OrientedBoundingBox const* box);
    bool has_opposite_triangle(RefObject* material);
    std::int32_t triangle_total();
    void read_triangle_vertices(std::array<std::int32_t, 3> const& indices, std::array<Vertex, 3>& vertices);
    static bool has_opposite_vertex(Vertex const& vertex, Vertex const* candidates);
    void accumulate_triangle_tangent_space(bool flipped, std::int32_t const* triangle, TangentSpaceCache& cache) const;
    void build_tangent_cache(bool flipped, TangentSpaceCache& cache) const;
    static bool accepts_collision_part(std::uint32_t part_index, SceneQueryMode const* mode, void* context);
    static bool accept_collision_ray_hit(std::uint32_t triangle_index, Vector3<float> const* hit_position, Vector3<float> const* normal,
                                         SceneQueryMode const* mode, void* context);
    static void triangle_vertices(std::uint32_t triangle_index, Triangle* triangle_vertices, void* context);
    std::vector<Vector3<float>> unique_positions() const;
    void apply_object_detail(std::int32_t level, char const* label);
    bool find_vertex_quad(std::int32_t source_index, VertexQuad& quad, Matrix4x3rm<float> const* position_transform);
};


struct MeshAttribute {
    MeshAttributeType type = MeshAttributeType::none;
    std::int32_t attribute = -1;
    std::int32_t count = 0;
    std::vector<std::byte> values;

    void resize(std::int32_t new_count);
    void initialize(MeshAttributeType new_type, std::int32_t new_attribute, std::int32_t new_count);
};

using MeshAttributeList = std::vector<std::unique_ptr<MeshAttribute>>;



struct EditableMesh : MeshBase {
    EditableMesh* as_editable_mesh() override;
    virtual void resize_vertices(std::int32_t count, bool keep_existing) = 0;
    virtual void set_vertex(std::int32_t index, Vertex const& vertex) = 0;
    virtual void remove_unreferenced_vertices() = 0;
    virtual void resize_node_entries(std::int32_t count, bool keep_existing) = 0;
    virtual void set_node_entry(std::int32_t index, StandardFace const& entry) = 0;
    virtual void remove_node_entry(std::int32_t index, bool swap_with_last) = 0;
};

struct StandardMesh : EditableMesh {
    StandardMesh();
    ~StandardMesh() override;
    StandardMesh* as_standard_mesh() override;
    std::int32_t get_vertex_count() const override;
    void get_vertex(std::int32_t index, Vertex* result) const override;
    void get_vertex_position(std::int32_t index, Vector3<float>* result) const override;
    bool set_vertex_position(std::int32_t index, Vector3<float> const* position) override;
    bool get_vertex_attribute(MeshAttributeType type, std::int32_t attribute, std::int32_t index, void* output) const override;
    bool set_vertex_attribute(MeshAttributeType type, std::int32_t attribute, std::int32_t index, void const* input) override;
    void transform_vertices(Matrix4x3rm<float> const* position_matrix, Matrix4x3rm<float> const* normal_matrix) override;
    void reorder_vertices_by_first_use() override;
    FaceList* node_container() const override;
    void resize_vertices(std::int32_t count, bool keep_existing) override;
    void set_vertex(std::int32_t index, Vertex const& vertex) override;
    void remove_unreferenced_vertices() override;
    void resize_node_entries(std::int32_t count, bool keep_existing) override;
    void set_node_entry(std::int32_t index, StandardFace const& entry) override;
    void remove_node_entry(std::int32_t index, bool swap_with_last) override;

    std::vector<Vertex> vertices;
    std::int32_t vertex_count = 0;
    StandardFaceList faces;
    MeshAttributeList attributes;

    void clear_vertices();
    void fill_vertex_colors(std::uint32_t color);
    void recompute_vertex_normals(bool only_zero_normals);
    MeshAttribute* find_or_create_attribute(MeshAttributeType type, std::int32_t attribute, std::int32_t count);
    IntrusivePointer<StandardMesh> clone() const;
    void assign_material(RefObject* material);
    std::int32_t resolve_vertex(Vertex const& vertex);
    void set_triangle(std::int32_t index, std::int32_t first, std::int32_t second, std::int32_t third, RefObject* material);
    void delete_doubled_faces(RefObject* material, bool verbose);

private:
    static void copy_floats(void* destination, void const* source, std::size_t count);
};

IntrusivePointer<StandardMesh> create_standard_mesh();

}
