#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/scene_object_instance_change.hpp"
#include "nolimits/scene_object_memento.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct Park;
struct SceneObjectInstance;

struct ChangeSceneryObjectPropertiesCommand : ParkCommand {
    static engine::IntrusivePointer<NLCommand> create(Park* park, std::int32_t instance_index,
                                                    SceneObjectInstanceChange const* change);

    engine::IntrusivePointer<SceneObjectMemento> state_before;
    engine::IntrusivePointer<SceneObjectMemento> state_after;
    SceneObjectInstanceChange change;
    std::int32_t instance_index = -1;
    bool first_execution = false;

    ChangeSceneryObjectPropertiesCommand(Park* owner, std::int32_t index, SceneObjectInstanceChange const* new_change);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;

private:
    static void store_memento(engine::IntrusivePointer<SceneObjectMemento>& target, SceneObjectInstance* instance);
};

}
