#include "nolimits/commands/replace_scene_objects_command.hpp"

#include "engine/allege.hpp"
#include "nolimits/park.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_arguments.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace nolimits {

ReplaceSceneObjectsCommand::ReplaceSceneObjectsCommand(Park* owner, std::vector<std::int32_t> instance_indices, engine::FilePath scene_object_path)
    : ParkCommand(owner), instance_indices(std::move(instance_indices)), scene_object_path(std::move(scene_object_path)) {
    set_name(this->instance_indices.size() == 1 ? "Replace Scene Object" : "Replace Scene Objects");
    std::sort(this->instance_indices.begin(), this->instance_indices.end());
}

void ReplaceSceneObjectsCommand::recreate_instance(engine::JobState* job_state, std::int32_t instance_index, engine::FilePath const& path,
                                                   SceneObjectMemento* memento) {
    park->remove_scene_object_instance(instance_index);
    std::int32_t result = 0;
    auto const scene_object = park->load_scene_object(*job_state, path, 0, nullptr, &result);
    ASSERT(scene_object != nullptr);
    SceneObjectInstanceArguments const arguments(memento);
    auto const instance = scene_object->create_instance(job_state, &arguments);
    instance->restore_pick_memento(memento);
    instance->set_pick_selected(true, 0);
    park->insert_scene_object_instance(instance_index, instance.get());
}

bool ReplaceSceneObjectsCommand::execute(engine::JobState* job_state) {
    auto const first_execution = replaced_instances.empty();
    for (std::size_t position = 0; position != instance_indices.size(); ++position) {
        auto const instance_index = instance_indices[position];
        if (first_execution) {
            auto* const instance = park->scene_object_instance_at(instance_index);
            auto created = instance->create_pick_memento(0, UINT64_MAX);
            replaced_instances.push_back({
                .memento = engine::IntrusivePointer<SceneObjectMemento>(static_cast<SceneObjectMemento*>(created.release_ownership())),
                .scene_object_path = instance->scene_object->path,
            });
        }
        recreate_instance(job_state, instance_index, scene_object_path, replaced_instances[position].memento.get());
    }
    return !instance_indices.empty();
}

void ReplaceSceneObjectsCommand::undo(engine::JobState* job_state) {
    for (std::size_t position = 0; position != instance_indices.size(); ++position) {
        auto const& replaced = replaced_instances[position];
        recreate_instance(job_state, instance_indices[position], replaced.scene_object_path, replaced.memento.get());
    }
}

}
