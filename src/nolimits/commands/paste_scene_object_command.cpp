#include "nolimits/commands/paste_scene_object_command.hpp"

#include "engine/job_progress_step.hpp"
#include "nolimits/park.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_arguments.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
namespace {
constexpr std::uint64_t PROGRESS_STEP_COUNT = 0x64;
}

PasteSceneObjectCommand::PasteSceneObjectCommand(Park* owner, std::shared_ptr<NLSceneObject> new_scene_object, engine::RefObject* new_memento,
                                                     engine::Vector3<float> const* new_translation, bool new_absolute_translation,
                                                     PasteSceneObjectPlacement const* new_placement)
    : ParkCommand(owner),
      scene_object(new_scene_object),
      memento(engine::IntrusivePointer<engine::RefObject>::retained(new_memento)),
      translation(*new_translation),
      placement(*new_placement),
      absolute_translation(new_absolute_translation) {
    set_name("Paste Scene Object");
}

PasteSceneObjectCommand::~PasteSceneObjectCommand() = default;

bool PasteSceneObjectCommand::execute(engine::JobState* job_state) {
    auto step = job_state->begin_progress_step(PROGRESS_STEP_COUNT);
    step.set(0x63, nullptr);
    auto* const target_park = park;
    auto* const pasted_scene_object = scene_object.get();
    instance_index = static_cast<std::int32_t>(target_park->scene_object_instances.size());
    SceneObjectInstanceArguments arguments;
    auto reference = pasted_scene_object->create_instance(job_state, &arguments);
    step.set(1, nullptr);
    park->insert_scene_object_instance(instance_index, reference.get());
    reference->restore_pick_memento(memento.get());
    if (absolute_translation) {
        reference->set_translation(translation);
    } else {
        engine::Vector3<float> const shifted = {.x = reference->translation.x + translation.x,
                                              .y = reference->translation.y + translation.y,
                                              .z = reference->translation.z + translation.z};
        reference->set_translation(shifted);
    }
    if (placement.has_rotation) {
        reference->set_rotation(placement.rotation);
    }
    if (placement.single_entry) {
        reference->set_placement_mode(InstancePlacementMode::free);
    }
    reference->update_transform(job_state);
    return true;
}

void PasteSceneObjectCommand::undo(engine::JobState*) {
    park->remove_scene_object_instance(instance_index);
    instance_index = -1;
}

engine::IntrusivePointer<NLCommand> PasteSceneObjectCommand::create(Park* park, std::shared_ptr<NLSceneObject> scene_object, engine::RefObject* memento,
                                                                    engine::Vector3<float> const* translation, bool absolute_translation,
                                                                    PasteSceneObjectPlacement const* placement) {
    return engine::IntrusivePointer<NLCommand>{new PasteSceneObjectCommand(park, scene_object, memento, translation, absolute_translation, placement)};
}
}
