#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/commands/park_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace nolimits {
struct Park;
struct NLSceneObject;

struct PasteSceneObjectPlacement {
    engine::Vector3<float> rotation;
    bool has_rotation = false;
    bool single_entry = false;
};

struct PasteSceneObjectCommand : ParkCommand {
    static engine::IntrusivePointer<NLCommand> create(Park* park, std::shared_ptr<NLSceneObject> scene_object, engine::RefObject* memento,
                                                    engine::Vector3<float> const* translation, bool absolute_translation,
                                                    PasteSceneObjectPlacement const* placement);

    std::shared_ptr<NLSceneObject> scene_object;
    engine::IntrusivePointer<engine::RefObject> memento;
    engine::Vector3<float> translation;
    std::int32_t instance_index = -1;
    PasteSceneObjectPlacement placement;
    bool absolute_translation = false;

    PasteSceneObjectCommand(Park* owner, std::shared_ptr<NLSceneObject> new_scene_object, engine::RefObject* new_memento,
                              engine::Vector3<float> const* new_translation, bool new_absolute_translation,
                              PasteSceneObjectPlacement const* new_placement);
    ~PasteSceneObjectCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};

}
