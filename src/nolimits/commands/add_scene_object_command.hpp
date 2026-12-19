#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/vector.hpp"
#include "nolimits/commands/park_command_with_index.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace nolimits {
struct Park;
struct NLSceneObject;

struct SceneObjectPlacement {
    engine::Vector3<float> translation;
    engine::Vector3<float> rotation;
    engine::Vector3<float> scale;
    bool apply_rotation = false;
    bool apply_scale = false;
    bool second_placement_mode = false;
};

struct AddSceneObjectCommand : ParkCommandWithIndex {
    static engine::IntrusivePointer<NLCommand> create(Park* park, std::shared_ptr<NLSceneObject> scene_object,
                                                    SceneObjectPlacement const* placement);

    std::string name;
    std::shared_ptr<NLSceneObject> scene_object;
    SceneObjectPlacement placement;
    std::int32_t instance_index = -1;

    AddSceneObjectCommand(Park* owner, std::shared_ptr<NLSceneObject> new_scene_object, SceneObjectPlacement const* new_placement);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    std::int32_t inserted_element_index() const override;
};

}
