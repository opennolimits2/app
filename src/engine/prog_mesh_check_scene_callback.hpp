#pragma once

#include "engine/file_path.hpp"
#include "engine/moving_object.hpp"
#include "engine/render_object.hpp"

#include <cstdint>

namespace engine {
struct ProgMeshCheckSceneCallback {
    virtual ~ProgMeshCheckSceneCallback() = default;
    virtual void check_scene(Model* model, FilePath const& path) const = 0;
    virtual std::int32_t check_node(Node* node, Model* model) const = 0;
};
}
