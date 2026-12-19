#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/standard_mesh.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct FilePath;
struct JobState;
struct Material;

struct SceneLoadOptions {
    bool first = false;
    bool second = true;
    bool y_up = false;
    bool head_nodes_to_cameras = false;
    bool target_nodes_to_look_at = false;
    bool autodesk_verbose = false;
    bool lightwave_scene_option = false;
    bool autodesk_assign_smoothing_groups = false;
    bool skinned_model = false;
    bool lightwave_option = false;
    bool mark_back_sides = false;
    bool collada_timed = false;
    bool autodesk_ignore_transforms = false;
};

void optimize_triangle_strips(std::uint32_t level, std::vector<StandardFace>& triangles, char const* name);

IntrusivePointer<Model> load_scene_model(JobState& job, FilePath const& file, FilePath const& directory, SceneLoadOptions* options);
std::size_t count_scene_model_triangles(Model* model, std::int32_t detail_level);

}
