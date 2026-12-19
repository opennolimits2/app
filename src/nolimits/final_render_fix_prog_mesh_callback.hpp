#pragma once

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/model.hpp"
#include "engine/node.hpp"
#include "engine/prog_mesh_check_scene_callback.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_model_flags.hpp"
#include "nolimits/template_collision.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
struct ModuleEntry;

struct FinalRenderFixProgMeshCallback : engine::ProgMeshCheckSceneCallback {
    FinalRenderFixProgMeshCallback(CoasterStyleSettings* settings, engine::JobState* job_state, PathTable* table, ModuleEntry* options,
                                     FinalRenderModelFlags const& flags);
    ~FinalRenderFixProgMeshCallback() override;

    CoasterStyleSettings* settings = nullptr;
    engine::JobState* job_state = nullptr;
    PathTable* table = nullptr;
    ModuleEntry* options = nullptr;
    std::unique_ptr<TemplateCollision> collision;
    FinalRenderModelFlags flags;

    void check_scene(engine::Model* model, engine::FilePath const& path) const override;
    std::int32_t check_node(engine::Node* node, engine::Model* model) const override;
};
}
