#pragma once

#include "engine/chunked_file.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/lightwave/lightwave_object_loader.hpp"
#include "engine/model_loader.hpp"
#include "engine/scene_model_loading.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
namespace collada {
struct Accessor;
struct Animation;
struct AnimationLibrary;
struct Asset;
struct BindMaterial;
struct Camera;
struct Controller;
struct ControllerSkin;
struct Effect;
struct EffectLibrary;
struct FloatArray;
struct GeometryLibrary;
struct Image;
struct IndexListPrimitive;
struct Input;
struct InstanceUrl;
struct Light;
struct MaterialLibrary;
struct MatrixTransform;
struct Mesh;
struct NameArray;
struct Node;
struct NodeLibrary;
struct Polylist;
struct Shading;
struct Source;
struct Transform;
struct Triangles;
struct VertexWeights;
struct VisualSceneLibrary;
}

struct XMLTagElement;
struct ColladaDocument;

struct ColladaLoader {
    ModelLoader model_loader;
    FilePath path;
    JobState* job_state = nullptr;
    std::unique_ptr<ColladaNameNode> name_chain;
    std::vector<char> number_buffer;
    ColladaLoadOptions* options = nullptr;

    ColladaDocumentReference parse(JobState* job, ColladaLoadOptions* options, File* file);
    void report_error(char const* message);
    void report_warning(char const* message);
    bool interpret(ColladaDocument* document, XMLTagElement* root);
    ColladaDocumentReference parse_collada_file(JobState* job, ColladaLoadOptions* options, File* file);

    template <typename Interpret>
    static bool interpret_step(XMLTagElement* tag, bool state, Interpret&& interpret);

    bool interpret_skin(collada::ControllerSkin* skin, XMLTagElement* tag);
    bool interpret_input_list(std::vector<std::unique_ptr<collada::Input>>* inputs, XMLTagElement* tag);
    static void read_inputs(XMLTagElement* tag, std::vector<std::unique_ptr<collada::Input>>& inputs);
    static void interpret_instance_urls(XMLTagElement* tag, char const* name, std::vector<std::unique_ptr<collada::InstanceUrl>>& instances);
    bool interpret_vertex_weights(collada::VertexWeights* weights, XMLTagElement* tag);
    bool interpret_controller_library(std::vector<std::unique_ptr<collada::Controller>>* controllers, XMLTagElement* tag);

    bool parse_float_list(std::int32_t line, char const* text, std::uint64_t count, double* values);
    bool parse_unsigned_list(char const* text, std::vector<std::uint32_t>& values);

    bool interpret_asset(collada::Asset* asset, XMLTagElement* tag);
    bool interpret_visual_scene_library(collada::VisualSceneLibrary* library, XMLTagElement* tag);
    bool interpret_node_library(collada::NodeLibrary* library, XMLTagElement* tag);
    bool interpret_camera_library(std::vector<std::unique_ptr<collada::Camera>>* cameras, XMLTagElement* tag);
    bool interpret_light_library(std::vector<std::unique_ptr<collada::Light>>* lights, XMLTagElement* tag);
    bool interpret_image_library(std::vector<std::unique_ptr<collada::Image>>* images, XMLTagElement* tag);
    bool interpret_geometry_library(collada::GeometryLibrary* library, XMLTagElement* tag);
    bool interpret_animation_library(collada::AnimationLibrary* library, XMLTagElement* tag);
    bool interpret_material_library(collada::MaterialLibrary* library, XMLTagElement* tag);
    bool interpret_effect_library(collada::EffectLibrary* library, XMLTagElement* tag);
    bool interpret_scene(ColladaDocument* document, XMLTagElement* tag);
    bool interpret_effect(collada::Effect* effect, XMLTagElement* tag);
    bool interpret_animation(collada::Animation* animation, XMLTagElement* tag);
    bool interpret_mesh(collada::Mesh* mesh, XMLTagElement* tag);
    bool interpret_source(collada::Source* source, XMLTagElement* tag);
    bool interpret_index_list_primitive(collada::IndexListPrimitive* primitive, XMLTagElement* tag, char const* count_message, bool reserve_indices);
    bool interpret_polylist(collada::Polylist* polylist, XMLTagElement* tag);
    bool interpret_triangles(collada::Triangles* triangles, XMLTagElement* tag);
    bool interpret_float_array(collada::FloatArray* array, XMLTagElement* tag);
    bool interpret_name_array(collada::NameArray* array, XMLTagElement* tag);
    bool interpret_accessor(collada::Accessor* accessor, XMLTagElement* tag);
    bool interpret_shading(collada::Shading* shading, XMLTagElement* tag);
    bool interpret_node(collada::Node* node, XMLTagElement* tag);
    bool interpret_light(collada::Light* light, XMLTagElement* tag);
    bool read_transform_values(XMLTagElement* tag, collada::Transform& transform, std::uint64_t count, double* values, char const* missing_message,
                               char const* invalid_message);
    template <typename Derived>
    bool interpret_simple_transform(XMLTagElement* tag, std::vector<std::unique_ptr<collada::Transform>>& transforms, char const* missing_message,
                                    char const* invalid_message);
    bool interpret_transforms(XMLTagElement* tag, std::vector<std::unique_ptr<collada::Transform>>& transforms);
    bool interpret_matrix_transform(collada::MatrixTransform* transform, XMLTagElement* tag);
    bool interpret_bind_material(collada::BindMaterial* bind_material, XMLTagElement* tag);
};
}
