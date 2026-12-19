#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/matrix.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/matrix3x3.hpp"
#include "engine/face_list.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_face_list.hpp"
#include "engine/ref_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/shared_resource.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"
#include "nolimits/beam_option.hpp"
#include "nolimits/bolt_instance.hpp"
#include "nolimits/support_profile_shape.hpp"
#include "nolimits/track_trace.hpp"
#include "nolimits/template_polygon.hpp"
#include "nolimits/creation_vertex.hpp"
#include "nolimits/template_collision.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct FilePath;
struct Material;
struct Model;
struct NodeCache;
}

namespace nolimits {
struct BoxTexture;
struct Track;

void frame_between_points(engine::Vector3<float> const& from, engine::Vector3<float> const& to, engine::Matrix4x3rm<float>& frame,
                          engine::Vector3<float>* center, float* distance, float roll);

namespace circle_flag {
inline constexpr std::uint32_t REVERSED_WINDING = 0x2;
inline constexpr std::uint32_t TRIANGLES = 0x4;
inline constexpr std::uint32_t INVERTED_NORMALS = 0x8;
inline constexpr std::uint32_t REVERSED_ORDER = 0x10;
inline constexpr std::uint32_t CLOSED = 0x20;
inline constexpr std::uint32_t SWAPPED_TEXTURE_AXES = 0x40;
inline constexpr std::uint32_t ARC = 0x80;
inline constexpr std::uint32_t CUT_BY_PLANE = 0x100;
inline constexpr std::uint32_t POLAR_TEXTURE_MAPPING = 0x200;
inline constexpr std::uint32_t PLANAR_TEXTURE_MAPPING = 0x400;
inline constexpr std::uint32_t MIRRORED_TEXTURE = 0x800;
inline constexpr std::uint32_t LOWERED_BY_SECOND_PLANE = 0x1000;
inline constexpr std::uint32_t RAISED_BY_SECOND_PLANE = 0x2000;
}

struct CircleSetup {
    std::uint32_t flags = 0;
    engine::Vector3<float> first_plane_normal;
    engine::Vector3<float> second_plane_normal;
    engine::Vector2<float> center_offset;
    float end_angle = 0;
    float start_angle = 0;
    engine::Vector2<float> texture_offset;
    engine::Vector2<float> texture_scale;
    float texture_height_scale = 0;
};

namespace tube_option {
inline constexpr std::uint32_t CLOSED = 0x1;
inline constexpr std::uint32_t START_CAP = 0x4;
inline constexpr std::uint32_t END_CAP = 0x8;
}

struct CreationMesh : engine::EditableMesh {
    CreationMesh();
    ~CreationMesh() override;
    std::int32_t get_vertex_count() const override;
    void get_vertex(std::int32_t index, engine::Vertex* result) const override;
    void get_vertex_position(std::int32_t index, engine::Vector3<float>* result) const override;
    bool set_vertex_position(std::int32_t index, engine::Vector3<float> const* position) override;
    engine::Vector3<float> const* tangent(std::int32_t index, engine::TangentSpaceCache& cache) const override;
    engine::Vector3<float> const* binormal(std::int32_t index, engine::TangentSpaceCache& cache) const override;
    void reorder_vertices_by_first_use() override;
    engine::FaceList* node_container() const override;
    void resize_vertices(std::int32_t count, bool keep_existing) override;
    void set_vertex(std::int32_t index, engine::Vertex const& vertex) override;
    void remove_unreferenced_vertices() override;
    void resize_node_entries(std::int32_t count, bool keep_existing) override;
    void set_node_entry(std::int32_t index, engine::StandardFace const& entry) override;
    void remove_node_entry(std::int32_t index, bool swap_with_last) override;

    engine::StandardFaceList faces;
    std::vector<CreationVertex> vertices;
    std::size_t face_list_depth = 0;
    std::vector<std::unique_ptr<engine::StandardFaceList>> face_lists;

    engine::StandardFaceList* active_face_list();
    void set_face_list_depth(std::size_t depth);
    void merge_face_lists();
    void add_vertex(CreationVertex const& vertex);
    void add_face(engine::StandardFace const& face);
    bool can_merge(CreationMesh const* other) const;
    void merge(CreationMesh const* other);
    engine::IntrusivePointer<engine::MeshBase> create_secondary_mesh(bool non_solid) const;
};

using TemplatePolygons = std::vector<std::unique_ptr<TemplatePolygon>>;

struct CreationMeshBuilder;

struct TextureMappingOptions {
    engine::Vector3<float> scale = {.x = 0.7692308f, .y = 0.7692308f, .z = 0.7692308f};
    engine::Vector3<float> offset_position = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    bool randomizes_offset = false;
    bool alternative_axis = false;
};

struct CreationMeshTemplate : engine::SharedResource {
    ~CreationMeshTemplate() override;

    std::vector<engine::StandardFace> faces;
    std::vector<engine::Vertex> vertices;
    std::vector<engine::IntrusivePointer<engine::Material>> materials;
    std::unique_ptr<TemplateCollision> collision;
    engine::AxisAlignedBoundingBox bounds;
    bool uses_builder_color = false;

    void clear();
    void build_collision(engine::Model* model);
    void compact_vertices();
    engine::IntrusivePointer<engine::Material> find_material(char const* name) const;
    void replace_material(engine::Material* previous, engine::RefObject* replacement);
    void fill(TemplatePolygons* polygons, engine::MeshBase* mesh, engine::FilePath const* base_path, TextureMappingOptions const& options);
    void append_model_to_builder(CreationMeshBuilder* builder, TextureMappingOptions const& options,
                                 std::map<std::string, engine::IntrusivePointer<engine::RefObject>> const* replacement_materials) const;
    void append_model(CreationMeshBuilder* builder) const;
};

engine::Matrix3x3<float> texture_basis(engine::Vector3<float> const& normal, bool alternative_axis);

namespace profile_ring_flag {
inline constexpr std::uint32_t CAP = 0x1;
inline constexpr std::uint32_t INVERTED_NORMALS = 0x2;
inline constexpr std::uint32_t CUT_BY_PLANE = 0x4;
inline constexpr std::uint32_t SWAPPED_TEXTURE_AXES = 0x8;
inline constexpr std::uint32_t PLANAR_HEIGHT = 0x10;
}

struct ProfileRingSetup {
    std::uint32_t flags = 0;
    engine::Vector3<float> plane_normal;
    float texture_height_scale = 0;
    engine::Vector2<float> texture_scale;
    engine::Vector2<float> texture_offset;
};

struct CapPoint {
    engine::Vector2<float> position;
    engine::Vector2<float> normal;
    bool in_cap = false;
};

}
