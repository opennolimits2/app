#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/dbo_format.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/tree_tool.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct NLSceneObject;
struct TreeItLod;

struct TreeItLod {
    engine::IntrusivePointer<engine::Model> model;
    engine::dboformat::DboReference dbo;
    std::shared_ptr<NLSceneObject> scene_object;
    std::vector<TreeItMaterial> materials;
    engine::FilePath path;

    TreeItLod() = default;
    TreeItLod(TreeItLod const&) = delete;
    TreeItLod& operator=(TreeItLod const&) = delete;
    void analyze_tree_it_vertex_colors();
};
}
