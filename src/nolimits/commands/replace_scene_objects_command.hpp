#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/scene_object_memento.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {

struct ReplaceSceneObjectsCommand : ParkCommand {
    ReplaceSceneObjectsCommand(Park* owner, std::vector<std::int32_t> instance_indices, engine::FilePath scene_object_path);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;

private:
    struct ReplacedInstance {
        engine::IntrusivePointer<SceneObjectMemento> memento;
        engine::FilePath scene_object_path;
    };

    void recreate_instance(engine::JobState* job_state, std::int32_t instance_index, engine::FilePath const& path, SceneObjectMemento* memento);

    std::vector<std::int32_t> instance_indices;
    engine::FilePath scene_object_path;
    std::vector<ReplacedInstance> replaced_instances;
};

}
