#include "nolimits/script_entity.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "nolimits/nativemethods/native_methods.hpp"
#include "nolimits/play_session.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/script.hpp"
#include "nolimits/script_collection.hpp"
#include "nolimits/script_runner.hpp"

#ifdef EXTENSION
#include "nolimits/lua/lua_scripts.hpp"
#endif

#include <cstddef>
#include <cstdint>
#include <new>
#include <utility>
#include <vector>

namespace nolimits {
namespace {

void add_script_state(std::vector<engine::IntrusivePointer<engine::nlvm::VMState>>* states, engine::IntrusivePointer<engine::nlvm::VMState>& created, std::int32_t owner_index,
                      engine::RefObject* native_object) {
    auto* const state = states->emplace_back(std::move(created)).get();
    state->owner_index = owner_index;
    state->native_set_native_object(&plugin_vm_state_key, native_object);
}
}

void ScriptCollection::create_environment_scripts(engine::JobState* job, ScriptRunner* runner, std::vector<engine::IntrusivePointer<engine::nlvm::VMState>>* states,
                                                  engine::RefObject* native_object, bool second_mode_blocked, std::int32_t owner_index) const {
    ASSERT(states->empty());
    if (!script_files.empty()) {
        Script script;
        for (auto const& path : script_files) {
            if (!script.load_file(job, &path)) {
                continue;
            }
            auto created = runner->create_script_state(job, &script, second_mode_blocked);
            if (created.get() == nullptr) {
                continue;
            }
            add_script_state(states, created, owner_index, native_object);
        }
    }
    for (auto const& script : scripts) {
        auto created = runner->create_script_state(job, &script, second_mode_blocked);
        if (created.get() == nullptr) {
            continue;
        }
        add_script_state(states, created, owner_index, native_object);
    }
}

ScriptEntity* create_script_entity(std::int32_t owner_entity_id) {
    return new ScriptEntity(owner_entity_id);
}

bool SceneObjectInstance::create_scene_object_scripts(engine::JobState* job, ScriptRunner* runner, std::int32_t owner_index) {
    if ((scene_object->data.flags & scene_object_flags::world_entity) != 0) {
        return false;
    }
#ifdef EXTENSION
    if (lua::create_scene_object_script(this)) {
        return true;
    }
#endif
    auto const& scripts = scene_object->data.scripts;
    if (scripts.scripts.empty() && scripts.script_files.empty()) {
        return false;
    }
    engine::IntrusivePointer<ScriptEntity> const script_entity(create_script_entity(entity_id));
    auto& instance_scripts = ensure_instance_scripts();
    scene_object->data.scripts.create_environment_scripts(job, runner, &instance_scripts.script_states,
                                                          static_cast<engine::RefObject*>(script_entity.get()), false, owner_index);
    return true;
}

void SceneObjectInstance::start_scene_object_scripts() {
#ifdef EXTENSION
    lua::start_scene_object_script(this);
#endif
    if (scripts != nullptr) {
        start_environment_scripts(&scripts->script_states);
    }
}

void SceneObjectInstance::stop_scene_object_scripts(engine::JobState*, ScriptRunner* runner) {
#ifdef EXTENSION
    lua::stop_scene_object_script(this);
#endif
    if (scripts != nullptr) {
        runner->stop_environment_scripts(&scripts->script_states);
    }
}
}
