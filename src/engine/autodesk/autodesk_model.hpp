#pragma once

#include "engine/autodesk/texture_map_3ds.hpp"
#include "engine/autodesk/vertex_3ds.hpp"
#include "engine/file_path.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

struct Material;
struct Model;
struct Node;
struct SceneLoadOptions;
template <typename Object>
class IntrusivePointer;

}

namespace engine::autodesk {
struct Material_3DS;
struct Mesh_3DS;
struct Dummy_3DS;
struct Light_3DS;
struct Camera_3DS;
struct Instance_3DS;
enum class NodeType;

struct SplineParameters_3DS {
    float tension = 0;
    float continuity = 0;
    float bias = 0;
    float ease_to = 0;
    float ease_from = 0;
};

struct VectorKey_3DS {
    std::uint32_t frame = 0;
    std::uint16_t flags = 0;
    SplineParameters_3DS spline;
    Vector3<float> value;

    VectorKey_3DS() {}
};

struct RotationKey_3DS {
    std::uint32_t frame = 0;
    std::uint16_t flags = 0;
    SplineParameters_3DS spline;
    float angle = 0;
    Vector3<float> axis;

    RotationKey_3DS() {}
};

struct Node_3DS {
    Node_3DS() = default;
    explicit Node_3DS(std::string const& name) : name(name) {}
    virtual ~Node_3DS() = 0;

    std::uint16_t node_id = 0;
    std::uint16_t parent_index = 0xffff;
    Vector3<float> pivot;
    Node_3DS* parent = nullptr;
    std::string name;
    std::vector<VectorKey_3DS> position_keys;
    std::uint16_t position_flags = 0;
    std::vector<RotationKey_3DS> rotation_keys;
    std::uint16_t rotation_flags = 0;
    std::vector<VectorKey_3DS> scale_keys;
    std::uint16_t scale_flags = 0;

    virtual Dummy_3DS const* as_dummy() const;
    virtual Light_3DS const* as_light() const;
    virtual Camera_3DS const* as_camera() const;
    virtual Instance_3DS const* as_instance() const;
    void set_name(std::string const& text);
    void convert_position_keys(Node* target, double frame_rate, float scale) const;
    void convert_rotation_keys(Node* target, double frame_rate) const;
    void convert_scale_keys(Node* target, double frame_rate) const;

private:
    static double key_time(std::uint32_t frame, double frame_rate);
};

struct Camera_3DS : Node_3DS {
    Camera_3DS(std::string const& name, Vector3<float> const& position, Vector3<float> const& target, float roll, float lens)
        : Node_3DS(name), position(position), target(target), roll(roll), lens(lens) {}

    Vector3<float> position;
    Vector3<float> target;
    float roll = 0;
    float lens = 0;

    Camera_3DS const* as_camera() const override;
    Vector3<float> const* position_pointer() const;
    Vector3<float> const* target_pointer() const;
};

struct Light_3DS : Node_3DS {
    explicit Light_3DS(std::string const& name) : Node_3DS(name) {}

    Vector3<float> position;
    Vector3<float> color;
    Vector3<float> spot_target;
    float multiplier = 1;
    float inner_range = 80;
    float outer_range = 200;
    float hotspot = 43;
    float falloff = 45;
    bool enabled = true;
    bool attenuated = false;
    bool spotlight = false;

    Light_3DS const* as_light() const override;
};

struct Dummy_3DS : Node_3DS {
    Dummy_3DS const* as_dummy() const override;
};

struct Instance_3DS : Node_3DS {
    Instance_3DS(std::string const& name, Mesh_3DS* mesh) : Node_3DS(name), mesh(mesh) {}

    Mesh_3DS* mesh = nullptr;

    Instance_3DS const* as_instance() const override;
};

using CameraReference = std::unique_ptr<Camera_3DS>;
using LightReference = std::unique_ptr<Light_3DS>;
using DummyReference = std::unique_ptr<Dummy_3DS>;
using InstanceReference = std::unique_ptr<Instance_3DS>;

struct Color_3DS {
    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;
};

using TextureMapReference = std::unique_ptr<TextureMap_3DS>;

struct Material_3DS {
    std::string name;
    TextureMapReference texture_map;
    TextureMapReference reflection_map;
    TextureMapReference bump_map;
    std::uint16_t shininess = 0;
    std::uint16_t shininess_strength = 0;
    std::uint16_t transparency = 0;
    Color_3DS diffuse;
    Color_3DS specular;
    Color_3DS ambient;
    bool two_sided = false;
    bool has_ambient = false;

    void set_name(char const* text);
    void set_texture_map(TextureMapReference& map);
    void set_reflection_map(TextureMapReference& map);
    void set_bump_map(TextureMapReference& map);
    IntrusivePointer<Material> convert_material(bool two_sided_enabled) const;

private:
    static std::uint8_t channel_from_specular(std::uint8_t channel, std::uint16_t strength);
};

using MaterialReference = std::unique_ptr<Material_3DS>;

struct Face_3DS {
    Material_3DS* material = nullptr;
    std::array<std::uint16_t, 3> vertex_indices;
    std::uint16_t flags;
    std::uint32_t smoothing_group;
};

struct Mesh_3DS {
    std::string name;
    Matrix4x4<float> matrix = Matrix4x4<float>::identity();
    std::unique_ptr<Vertex_3DS[]> vertices;
    std::unique_ptr<Face_3DS[]> faces;
    std::int32_t vertex_count = 0;
    std::int32_t face_count = 0;
    bool mirrored = false;

    void set_face_count(std::int32_t count);
    void set_vertex_count(std::int32_t count);
    void set_matrix(Matrix4x4<float> const& transformation);
};

using MeshReference = std::unique_ptr<Mesh_3DS>;

struct Model_3DS {
    std::vector<MeshReference> meshes;
    std::vector<CameraReference> cameras;
    std::vector<LightReference> lights;
    std::vector<DummyReference> dummies;
    std::vector<InstanceReference> instances;
    std::vector<MaterialReference> materials;
    std::string error;
    FilePath file_path;
    float master_scale = 1;
    Vector3<float> ambient_light;
    bool has_ambient_light = false;

    void set_file_path(FilePath const& path);
    std::int32_t mesh_count() const;
    Mesh_3DS* mesh(std::int32_t index) const;
    std::int32_t add_mesh(MeshReference& added);
    void add_camera(CameraReference camera);
    void add_light(LightReference light);
    Dummy_3DS* add_dummy(DummyReference dummy);
    Instance_3DS* add_instance(InstanceReference instance);
    Material_3DS* add_material(MaterialReference& material);
    Material_3DS* find_material(char const* material_name) const;
    void set_error(char const* message);
    bool validate(std::string& message) const;
    void assign_missing_smoothing_groups() const;
    Node_3DS* attach_node(std::string const& name, NodeType type);
    IntrusivePointer<Model> convert(FilePath const& directory, SceneLoadOptions* options);

private:
    static Vector3<float> converted_vector(Vector3<float> const& source, float scale);
};

using ModelReference = std::unique_ptr<Model_3DS>;
}
