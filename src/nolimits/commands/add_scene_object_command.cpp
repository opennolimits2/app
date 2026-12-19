#include "nolimits/commands/add_scene_object_command.hpp"

#include "engine/job_progress_step.hpp"
#include "engine/matrix.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_arguments.hpp"
#include "nolimits/scene_object_instance_control.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
namespace {
constexpr std::uint64_t PROGRESS_STEP_COUNT = 0x64;

engine::Vector3<float> composed_rotation(engine::Vector3<float> const* instance_rotation, engine::Vector3<float> const* placement_rotation) {
    engine::Vector3<float> const no_translation = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    engine::Vector3<float> const unit_scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    engine::Matrix4x3rm<float> instance_frame;
    compose_instance_frame(instance_rotation, &no_translation, &unit_scale, &instance_frame);
    engine::Matrix4x3rm<float> placement_frame;
    compose_instance_frame(placement_rotation, &no_translation, &unit_scale, &placement_frame);
    auto const combined = placement_frame * instance_frame;
    engine::Vector3<float> rotation;
    engine::Vector3<float> translation;
    engine::Vector3<float> scales;
    decompose_scene_object_matrix(combined, rotation, translation, scales);
    return rotation;
}

engine::Vector3<float> composed_scale(engine::Vector3<float> const* instance_scale, engine::Vector3<float> const* placement_scale) {
    engine::Vector3<float> const no_rotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    engine::Vector3<float> const no_translation = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    engine::Matrix4x3rm<float> instance_frame;
    compose_instance_frame(&no_rotation, &no_translation, instance_scale, &instance_frame);
    engine::Matrix4x3rm<float> placement_frame;
    compose_instance_frame(&no_rotation, &no_translation, placement_scale, &placement_frame);
    auto const combined = placement_frame * instance_frame;
    engine::Vector3<float> rotation;
    engine::Vector3<float> translation;
    engine::Vector3<float> scales;
    decompose_scene_object_matrix(combined, rotation, translation, scales);
    return scales;
}
}

AddSceneObjectCommand::AddSceneObjectCommand(Park* owner, std::shared_ptr<NLSceneObject> new_scene_object,
                                                 SceneObjectPlacement const* new_placement)
    : ParkCommandWithIndex(owner),
      name(new_scene_object->data.default_instance_name),
      scene_object(new_scene_object),
      placement(*new_placement) {
    clamp_to_park_bounds(placement.translation);
    set_name("Add Scene Object");
}

bool AddSceneObjectCommand::execute(engine::JobState* job_state) {
    auto step = job_state->begin_progress_step(PROGRESS_STEP_COUNT);
    step.set(0x63, nullptr);
    instance_index = static_cast<std::int32_t>(park->scene_object_instances.size());
    SceneObjectInstanceArguments arguments;
    arguments.position = placement.translation;
    auto reference = scene_object.get()->create_instance(job_state, &arguments);
    auto* const instance = reference.get();
    instance->set_name(name);
    if (placement.apply_rotation) {
        instance->set_rotation(composed_rotation(&instance->rotation, &placement.rotation));
    }
    if (placement.apply_scale) {
        instance->set_scale(composed_scale(&instance->scale, &placement.scale));
    }
    if (placement.second_placement_mode) {
        instance->set_placement_mode(InstancePlacementMode::free);
    }
    step.set(1, nullptr);
    park->insert_scene_object_instance(instance_index, instance);
    instance->update_transform(job_state);
    return true;
}

void AddSceneObjectCommand::undo(engine::JobState*) {
    park->remove_scene_object_instance(instance_index);
    instance_index = -1;
}

std::int32_t AddSceneObjectCommand::inserted_element_index() const {
    return instance_index;
}

engine::IntrusivePointer<NLCommand> AddSceneObjectCommand::create(Park* park, std::shared_ptr<NLSceneObject> scene_object,
                                                                  SceneObjectPlacement const* placement) {
    return engine::IntrusivePointer<NLCommand>{new AddSceneObjectCommand(park, scene_object, placement)};
}
}
