#pragma once

#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {

struct XMLTagElement;

}

namespace engine::collada {

struct ExportIdentifiers;
struct Node;
struct NodeInstances;

template <typename Element>
std::unique_ptr<Element> make_default_initialized() {
    return std::unique_ptr<Element>(new Element);
}

enum class UpAxis {
    x_up,
    y_up,
    z_up,
};

struct Unit {
    double meters = 1.0;
    std::string name = "meter";
};

struct Asset {
    std::unique_ptr<UpAxis> up_axis;
    std::unique_ptr<Unit> unit;
    std::unique_ptr<std::string> created;
    std::unique_ptr<std::string> modified;
    std::unique_ptr<std::string> authoring_tool;
};

struct Input {
    std::string semantic;
    std::string source;
    std::uint32_t offset = 0;
    bool has_offset = false;
};

struct FloatArray {
    std::string id;
    std::string name;
    std::uint32_t count = 0;
    std::vector<double> values;
};

struct NameArray {
    std::string id;
    std::vector<std::string> names;
    std::uint32_t count = 0;
};

struct Param {
    std::string sid;
    std::string name;
    std::string type;
    std::string semantic;
};

struct Accessor {
    std::vector<std::unique_ptr<Param>> params;
    std::string source;
    std::uint32_t count = 0;
    std::uint32_t offset = 0;
    std::uint32_t stride = 1;
    bool has_offset = false;

    void add_parameter();
    void add_parameter(char const* name);
    void write_to_tag(XMLTagElement* parent) const;
};

struct TechniqueCommon {
    std::unique_ptr<Accessor> accessor;
};

struct Source {
    std::string id;
    std::string name;
    std::unique_ptr<Asset> asset;
    std::unique_ptr<FloatArray> float_array;
    std::unique_ptr<TechniqueCommon> technique_common;
    std::unique_ptr<NameArray> name_array;
    std::unique_ptr<NameArray> idref_array;
    bool read_matrices(std::vector<Matrix4x4<double>>& matrices) const;
    bool read_column(std::uint64_t column, std::vector<double>& values, std::string& parameter_name) const;
    void decode_vector2(std::vector<Vector2<float>>& values) const;
    void decode_vector3(std::vector<Vector3<float>>& values) const;
    void decode_color(std::vector<std::uint32_t>& values) const;
    void decode_joint_names(std::vector<std::string>& joint_names) const;
    void decode_inverse_bind_matrices(std::vector<Matrix4x4<float>>& inverse_binds) const;
    std::vector<double> const* decode_weight_values() const;
    FloatArray& add_float_array(ExportIdentifiers& identifiers);
    Accessor& add_accessor(ExportIdentifiers& identifiers);
    void write_to_tag(XMLTagElement* parent) const;

private:
    static bool is_floating_point_type(std::string const& type);
};

struct Vertices {
    std::string id;
    std::string name;
    std::vector<std::unique_ptr<Input>> inputs;
};

struct Polylist {
    std::string name;
    std::string material;
    std::vector<std::unique_ptr<Input>> inputs;
    std::vector<std::uint32_t> vertex_counts;
    std::vector<std::uint32_t> indices;
    std::uint32_t count = 0;
};

struct Triangles {
    std::unique_ptr<Triangles> next;
    std::string name;
    std::string material;
    std::vector<std::unique_ptr<Input>> inputs;
    std::vector<std::uint32_t> indices;
    std::uint32_t count = 0;

    Triangles() = default;
    Triangles(Triangles const&) = delete;
    Triangles& operator=(Triangles const&) = delete;
    ~Triangles();
};

struct IndexListPrimitive {
    std::string name;
    std::string material;
    std::vector<std::unique_ptr<Input>> inputs;
    std::vector<std::unique_ptr<std::vector<std::uint32_t>>> index_lists;
    std::uint32_t count = 0;
};

struct Mesh {
    std::vector<std::unique_ptr<Source>> sources;
    Vertices vertices;
    std::vector<std::unique_ptr<Polylist>> polylists;
    std::unique_ptr<Triangles> triangles;
    std::vector<std::unique_ptr<IndexListPrimitive>> polygons;
    std::vector<std::unique_ptr<IndexListPrimitive>> triangle_fans;
    std::vector<std::unique_ptr<IndexListPrimitive>> triangle_strips;

    Source& add_source(ExportIdentifiers& identifiers);
    Source* find_referenced_source(std::string const& reference) const;
};

struct Geometry {
    std::string id;
    std::string name;
    std::unique_ptr<Asset> asset;
    std::unique_ptr<Mesh> mesh;

    void write_to_tag(XMLTagElement* parent) const;
};

struct Image {
    std::string id;
    std::string name;
    std::string init_from;
};

struct Material {
    std::string id;
    std::string name;
    std::string effect_url;
};

struct Texture {
    std::string texture;
    std::string texcoord;
};

struct ColorOrTexture {
    std::unique_ptr<std::array<float, 4>> color;
    std::unique_ptr<Texture> texture;

    void write_to_tag(XMLTagElement* parent, char const* name) const;
};

struct Shading {
    ColorOrTexture diffuse;
    ColorOrTexture ambient;
    ColorOrTexture specular;
    ColorOrTexture emission;
    double shininess = 0.0;
    bool has_shininess = false;

    void attach_texture(std::string const& image_identifier);
    void write_to_tag(XMLTagElement* parent) const;
};

struct Surface {
    std::string type;
    std::string init_from;
};

struct Sampler2D {
    std::string source;
    std::string image_url;
};

struct NewParam {
    std::string sid;
    std::unique_ptr<Surface> surface;
    std::unique_ptr<Sampler2D> sampler;

    void write_to_tag(XMLTagElement* parent) const;
};

struct Effect {
    std::string id;
    std::string name;
    std::unique_ptr<Shading> lambert;
    std::unique_ptr<Shading> phong;
    std::unique_ptr<Shading> blinn;
    std::vector<std::unique_ptr<NewParam>> new_params;
};

struct Camera {
    std::string id;
    std::string name;
};

enum class LightType {
    unspecified,
    point,
    spot,
};

struct Light {
    std::string id;
    std::string name;
    std::array<double, 3> color{};
    double falloff_angle = 0.0;
    bool has_falloff_angle = false;
    bool has_color = false;
    LightType type = LightType::unspecified;
};

struct Sampler {
    std::string id;
    std::vector<std::unique_ptr<Input>> inputs;

    void add_input(char const* semantic, std::string const& source_identifier);
};

struct Channel {
    std::string source;
    std::string target;
};

struct Animation {
    std::string id;
    std::string name;
    std::vector<std::unique_ptr<Animation>> animations;
    std::vector<std::unique_ptr<Source>> sources;
    std::vector<std::unique_ptr<Sampler>> samplers;
    std::vector<std::unique_ptr<Channel>> channels;

    void convert(std::map<Node const*, NodeInstances>* map) const;
    void convert_channel(std::map<Node const*, NodeInstances>* map, std::unique_ptr<Input> const* inputs_begin, std::unique_ptr<Input> const* inputs_end,
                         std::string const* node_id, std::string const* component) const;
    void write_to_tag(XMLTagElement* parent) const;
};

struct VertexWeights {
    std::vector<std::unique_ptr<Input>> inputs;
    std::vector<std::uint32_t> vertex_counts;
    std::vector<std::uint32_t> indices;
    std::uint32_t count = 0;
};

struct ControllerSkin {
    std::string source;
    std::unique_ptr<std::array<double, 16>> bind_shape_matrix;
    std::vector<std::unique_ptr<Source>> sources;
    std::unique_ptr<std::vector<std::unique_ptr<Input>>> joints;
    std::unique_ptr<VertexWeights> vertex_weights;
};

struct Controller {
    std::string id;
    std::unique_ptr<ControllerSkin> skin;
};

enum class TransformType {
    matrix,
    translate,
    rotate,
    scale,
    skew,
    look_at,
};

struct MatrixTransform;
struct TranslateTransform;
struct RotateTransform;
struct ScaleTransform;

struct Transform {
    std::string sid;
    TransformType type = TransformType::matrix;

    explicit Transform(TransformType transform_type)
        : type(transform_type) {
    }
    virtual ~Transform() = default;
    virtual void write_to_tag(XMLTagElement* parent) const;
    virtual std::unique_ptr<Transform> duplicate() const = 0;
    virtual MatrixTransform* as_matrix_transform();
    virtual ScaleTransform* as_scale_transform();
    virtual TranslateTransform* as_translate_transform();
    virtual RotateTransform* as_rotate_transform();
};

struct InstanceUrl {
    std::string url;
};

struct InstanceMaterial {
    std::string sid;
    std::string name;
    std::string symbol;
    std::string target;
};

struct BindMaterial {
    std::vector<std::unique_ptr<InstanceMaterial>> instance_materials;
};

struct InstanceGeometry {
    std::string url;
    std::unique_ptr<BindMaterial> bind_material;
};

struct InstanceController {
    std::string url;
    std::unique_ptr<BindMaterial> bind_material;
};

enum class NodeType {
    node,
    joint,
};

struct Node {
    std::string id;
    std::string name;
    std::string sid;
    NodeType type = NodeType::node;
    std::unique_ptr<Asset> asset;
    std::vector<std::unique_ptr<Node>> children;
    std::vector<std::unique_ptr<Transform>> transforms;
    std::vector<std::unique_ptr<InstanceUrl>> instance_cameras;
    std::vector<std::unique_ptr<InstanceUrl>> instance_lights;
    std::vector<std::unique_ptr<InstanceGeometry>> instance_geometries;
    std::vector<std::unique_ptr<InstanceController>> instance_controllers;
    std::vector<std::unique_ptr<InstanceUrl>> instance_nodes;

    template <typename Item>
    std::string const& instance_name(Item const* item) const {
        return name.empty() ? item->name : name;
    }
    void write_to_tag(XMLTagElement* parent) const;
};

struct VisualScene {
    std::string id;
    std::string name;
    std::unique_ptr<Asset> asset;
    std::vector<std::unique_ptr<Node>> nodes;
};

struct InstanceVisualScene {
    std::string url;
    std::string name;
    std::string sid;
};

struct NodeLibrary {
    std::string id;
    std::string name;
    std::unique_ptr<Asset> asset;
    std::vector<std::unique_ptr<Node>> nodes;
};

struct GeometryLibrary {
    std::string id;
    std::string name;
    std::unique_ptr<Asset> asset;
    std::vector<std::unique_ptr<Geometry>> geometries;
};

struct MaterialLibrary {
    std::string id;
    std::string name;
    std::vector<std::unique_ptr<Material>> materials;
};

struct EffectLibrary {
    std::string id;
    std::string name;
    std::vector<std::unique_ptr<Effect>> effects;
};

struct AnimationLibrary {
    std::string id;
    std::string name;
    std::vector<std::unique_ptr<Animation>> animations;
};

}

namespace engine {

struct File;
struct FilePath;
struct ModelLoader;

}
