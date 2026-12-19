#pragma once

#include "engine/collada/document.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine::collada {
struct VisualSceneLibrary {
    std::string id;
    std::string name;
    std::unique_ptr<Asset> asset;
    std::vector<std::unique_ptr<VisualScene>> visual_scenes;

    VisualScene* find_visual_scene(char const* identifier) const;
};
}
