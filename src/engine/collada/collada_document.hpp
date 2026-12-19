#pragma once

#include "engine/collada/document.hpp"
#include "engine/collada/visual_scene_library.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace engine {
struct File;
struct FilePath;
struct ModelLoader;

struct ColladaDocument {
    std::unique_ptr<collada::Asset> asset;
    collada::NodeLibrary node_library;
    collada::GeometryLibrary geometry_library;
    std::vector<std::unique_ptr<collada::Image>> images;
    collada::MaterialLibrary material_library;
    collada::EffectLibrary effect_library;
    collada::AnimationLibrary animation_library;
    std::vector<std::unique_ptr<collada::Controller>> controllers;
    collada::VisualSceneLibrary visual_scene_library;
    std::vector<std::unique_ptr<collada::Camera>> cameras;
    std::vector<std::unique_ptr<collada::Light>> lights;
    std::unique_ptr<collada::InstanceVisualScene> scene;
    bool trailing_flag = false;
    void write(File* file);
    collada::Image const* find_image(char const* identifier) const;
    void collect_image_paths(ModelLoader const* loader, std::vector<FilePath>* paths, bool name_only) const;
    void export_asset();
};
}
