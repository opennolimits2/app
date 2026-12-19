#include "nolimits/final_render_fix_prog_mesh_callback.hpp"

#include "engine/allege.hpp"
#include "engine/file.hpp"
#include "engine/intern/memory_file.hpp"
#include "engine/job_state.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/model_loading_steps.hpp"
#include "nolimits/model_post_processing.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section_device_meshes.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace nolimits {
FinalRenderFixProgMeshCallback::FinalRenderFixProgMeshCallback(CoasterStyleSettings* settings, engine::JobState* job_state, PathTable* table,
                                                                   ModuleEntry* options, FinalRenderModelFlags const& flags)
    : settings(settings), job_state(job_state), table(table), options(options), flags(flags) {}

FinalRenderFixProgMeshCallback::~FinalRenderFixProgMeshCallback() = default;

void FinalRenderFixProgMeshCallback::check_scene(engine::Model* model, engine::FilePath const& path) const {
    ASSERT(job_state != nullptr);
    ASSERT(table != nullptr);
    ASSERT(settings != nullptr);
    FinalRenderModelFlags model_flags = flags;
    model_flags.insert_missing_materials = true;
    if (options != nullptr && options->new_specular) {
        model_flags.new_specular = true;
    }
    if (collision != nullptr) {
        collision->build_collision_nodes(model, 0);
    }
    create_final_render_objects_from_model(job_state, table, model,
                                           settings, &model_flags, nullptr);
    build_wheel_spin_keys(model, &path);
    assign_wheel_detail_ranges(model);
    if (options != nullptr) {
        apply_module_entry_nodes(model, options);
    }
}

std::int32_t FinalRenderFixProgMeshCallback::check_node(engine::Node* node, engine::Model* model) const {
    if (node == nullptr || model == nullptr) {
        return 1;
    }
    if (node->owner == nullptr) {
        return 1;
    }
    if (engine::starts_with(node->name.c_str(), "SPECIALBOLT")) {
        return 0;
    }
    return engine::starts_with(node->name.c_str(), "SPECIALNUT") ? 0 : 1;
}
}
