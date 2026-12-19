#pragma once

#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "nolimits/instance_placement_mode.hpp"
#include "nolimits/script_parameter_value.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct XMLTagElement;
}

namespace nolimits {

struct NLSceneObject;

struct SceneObjectInstanceColorChange {
    std::uint32_t color = 0xff000000;
    bool enabled = false;
};

struct SceneObjectInstanceChange {
    std::string name;
    std::vector<engine::FilePath> user_texture_paths;
    ScriptParameterMap script_parameters;
    engine::Vector3<float> translation = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    engine::Vector3<float> scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    engine::Vector3<float> rotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    std::array<SceneObjectInstanceColorChange, 16> colors;
    InstancePlacementMode placement_mode = InstancePlacementMode::scene_object_default;
    bool keep_uniform_scale = false;
    bool dims_tunnel = false;
    bool locked = false;
    bool hidden = false;

    void read_custom_colors(engine::XMLTagElement* instance_tag);
    void read_script_parameters(engine::XMLTagElement* instance_tag, NLSceneObject* scene_object, engine::FilePath const& directory);
    void read_user_textures(engine::XMLTagElement* instance_tag, engine::FilePath const& directory);
};

}
