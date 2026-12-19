#include "nolimits/final_render_model_loading.hpp"

#include "engine/file.hpp"
#include "engine/game_object.hpp"
#include "engine/job_state.hpp"
#include "engine/prog_mesh_object.hpp"
#include "engine/shared_resource_class.hpp"
#include "engine/system.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/final_render_fix_prog_mesh_callback.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/final_render_shared_resource.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section_device_meshes.hpp"

#include <memory>
#include <string>
#include <utility>

namespace nolimits {

engine::SharedResourceClass& final_render_model_resource_class() {
    static engine::SharedResourceClass resource_class;
    return resource_class;
}

namespace {

struct WarningFlagScope {
    engine::JobState* job_state;
    bool previous;

    explicit WarningFlagScope(engine::JobState* state) : job_state(state), previous(state->content().errors_as_warnings) {
        state->content().errors_as_warnings = true;
    }

    ~WarningFlagScope() {
        job_state->content().errors_as_warnings = previous;
    }
};

}

std::shared_ptr<FinalRenderSharedResource> CoasterIntern::load_final_render_collision_resource(engine::JobState* job_state, engine::File* file,
                                                                                                   engine::SharedResourceKey const* key, PathTable* table,
                                                                                                   CoasterStyleSettings* settings,
                                                                                                   engine::ShaderFlag const* shader_flags,
                                                                                                   engine::GameObjectFlag const* construction_flags,
                                                                                                   ModuleEntry* options) {
    std::shared_ptr<FinalRenderSharedResource> result;
    FinalRenderFixProgMeshCallback callback(settings, job_state, table, options, {});
    callback.collision = std::make_unique<TemplateCollision>();
    WarningFlagScope const warning_scope(job_state);
    engine::IntrusivePointer<engine::ProgMeshObject> const object{new engine::ProgMeshObject(shader_flags, construction_flags)};
    if (!object->load(job_state, file, &callback)) {
        return result;
    }
    result = std::make_shared<FinalRenderSharedResource>(static_cast<engine::RefObject*>(object.get()));
    auto* const resource = result.get();
    if (callback.collision != nullptr && !callback.collision->is_empty()) {
        resource->collision = std::move(callback.collision);
    }
    engine::register_shared_resource(*key, result);
    shared_objects.push_back(result);
    return result;
}

engine::IntrusivePointer<engine::ProgMeshObject> CoasterIntern::load_final_render_prog_mesh(engine::JobState* job_state, engine::File* file,
                                                                                         engine::SharedResourceKey const* key, PathTable* table,
                                                                                         CoasterStyleSettings* settings, engine::ShaderFlag const* shader_flags,
                                                                                         engine::GameObjectFlag const* construction_flags, ModuleEntry* options,
                                                                                         FinalRenderModelFlags const* flags) {
    FinalRenderFixProgMeshCallback callback(settings, job_state, table, options, *flags);
    callback.flags.train_model = true;
    WarningFlagScope const warning_scope(job_state);
    engine::IntrusivePointer<engine::ProgMeshObject> result(new engine::ProgMeshObject(shader_flags, construction_flags));
    if (!result->load(job_state, file, &callback)) {
        result.reset();
        return result;
    }
    auto resource = std::make_shared<FinalRenderSharedResource>(static_cast<engine::RefObject*>(result.get()));
    engine::register_shared_resource(*key, resource);
    shared_objects.push_back(std::move(resource));
    return result;
}

}
