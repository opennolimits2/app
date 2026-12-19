#pragma once

#include "engine/lightwave/node_lws3.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <typeinfo>
#include <utility>
#include <vector>

namespace engine {
struct Node;
}

namespace engine::lightwave {
struct NullObject_LWS3;
struct LayerObject_LWS3;

enum class LightType_LWS3 {
    directional = 0,
    point = 1,
    spot = 2,
};

enum class LightFalloffType_LWS3 {
    off = 0,
    linear = 1,
    inverse_distance = 2,
    inverse_distance_squared = 3,
};

struct Light_LWS3 : Node_LWS3 {
    std::string name;
    LightType_LWS3 type = LightType_LWS3::directional;
    LightFalloffType_LWS3 falloff_type = LightFalloffType_LWS3::off;
    Vector3<float> color = {1.0f, 1.0f, 1.0f};
    float intensity = 1.0f;
    float range = 1.0f;
    float cone_angle = 30.0f;
    float edge_angle = 5.0f;
};

struct Camera_LWS3 : Node_LWS3 {
    std::string name;
};

struct Bone_LWS3 : Node_LWS3 {
    std::string name;
    std::string weight_map_name;
};

}

namespace engine {
struct BufferedTextReader;
struct File;
struct FilePath;
struct JobState;
struct Model;
struct ModelLoader;
template <typename Object>
class IntrusivePointer;

using LightwaveParentMap = std::map<lightwave::Node_LWS3*, std::uint32_t>;

enum class SceneItemType {
    object = 1,
    light = 2,
    camera = 3,
    bone = 4,
};

struct LightwaveScene {
    std::string source_name;
    std::vector<std::unique_ptr<lightwave::Node_LWS3>> lights;
    std::vector<std::unique_ptr<lightwave::Node_LWS3>> cameras;
    std::vector<std::unique_ptr<lightwave::Node_LWS3>> bones;
    std::vector<std::unique_ptr<lightwave::Node_LWS3>> objects;
    Vector3<float> ambient_color{1.0f, 1.0f, 1.0f};
    float ambient_intensity = 0.25f;
    float frames_per_second = 30.0f;

    template <typename Node>
    Node* add_light(std::unique_ptr<Node> light) {
        auto* const added = light.get();
        lights.push_back(std::move(light));
        return added;
    }

    template <typename Node>
    Node* add_camera(std::unique_ptr<Node> camera) {
        auto* const added = camera.get();
        cameras.push_back(std::move(camera));
        return added;
    }

    template <typename Node>
    Node* add_bone(std::unique_ptr<Node> bone) {
        auto* const added = bone.get();
        bones.push_back(std::move(bone));
        return added;
    }

    template <typename Node>
    Node* add_object(std::unique_ptr<Node> object) {
        auto* const added = object.get();
        objects.push_back(std::move(object));
        return added;
    }

    void resolve_parents(LightwaveParentMap* parents);
    std::vector<std::unique_ptr<lightwave::Node_LWS3>>* parent_candidates(SceneItemType type);
    void parse_commands(BufferedTextReader* reader);
    IntrusivePointer<Model> convert(JobState& job, FilePath const& directory, std::uint8_t first, bool layer_name_first, bool object_option,
                                    bool mark_back_sides, float scale);
    static std::unique_ptr<LightwaveScene> parse(ModelLoader* loader, JobState* job, File* file);

private:
    static bool outside_integer_range(std::int64_t value);
    static std::uint32_t hexadecimal_step(std::uint32_t accumulated, std::int32_t character);
};

}
