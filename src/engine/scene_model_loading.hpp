#pragma once

#include "engine/chunked_file.hpp"
#include "engine/collada_timer.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/lightwave/lightwave_object_loader.hpp"
#include "engine/lightwave/lightwave_scene.hpp"
#include "engine/lightwave/node_lws3.hpp"
#include "engine/log_function.hpp"
#include "engine/model_loader.hpp"
#include "engine/scene_model.hpp"
#include "engine/temp_c_string.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

namespace autodesk {

struct Model_3DS;

}

struct MaterialIdentifiers;
struct Model;

using ObjectFileLoader = ModelLoader;

struct ColladaNameNode {
    std::string name;
    std::unique_ptr<ColladaNameNode> next;
};

struct ColladaLoadOptions {
    bool first = true;
    bool second = false;
    bool timed = false;
};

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

struct JobState;
struct XMLTagElement;
struct ColladaDocument;
struct File;

using ColladaDocumentReference = std::unique_ptr<ColladaDocument>;

struct BufferedTextReader;
struct ObjectFileData;
struct ObjectMaterialLibrary;
struct GltfAsset;

using ObjectFileDataReference = std::unique_ptr<ObjectFileData>;
using LightwaveSceneReference = std::unique_ptr<LightwaveScene>;
using GltfAssetReference = std::unique_ptr<GltfAsset>;
using ColladaTimerReference = std::unique_ptr<ColladaTimer>;

double parse_lightwave_scene_double(std::string const& text, std::uint64_t& position);
std::int64_t parse_lightwave_scene_integer(std::string const& text, std::uint64_t& position);
void read_lightwave_motion(void* unused, BufferedTextReader* reader, lightwave::Node_LWS3* node);

ObjectFileDataReference parse_object_file(ObjectFileLoader* loader, JobState* job, File* file);
IntrusivePointer<Model> convert_object_file(JobState& job, ObjectFileData* data, FilePath const& directory, SceneLoadOptions* options);

ColladaTimerReference start_collada_timer(char const* name);

}
