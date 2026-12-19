#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/vector.hpp"

#include <array>
#include <map>
#include <string>

namespace engine {
struct MeshBase;
}

namespace nolimits {
struct SceneObjectClip {
    std::string mesh;
    float distance = 0.0f;
    float fade_distance_factor = 0.3f;
    bool whole_model = false;

    void assign(SceneObjectClip const& source);
    void apply_to_mesh(engine::FilePath const* path, engine::MeshBase* target_mesh, bool apply_fade) const;
};
}
