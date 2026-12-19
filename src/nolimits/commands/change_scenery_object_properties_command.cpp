#include "nolimits/commands/change_scenery_object_properties_command.hpp"

#include "engine/file_path.hpp"
#include "nolimits/park.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint32_t USER_TEXTURE_SLOT_COUNT = 16;

constexpr std::uint32_t LAST_COMPLETE_SLOT = 14;
}

void ChangeSceneryObjectPropertiesCommand::store_memento(engine::IntrusivePointer<SceneObjectMemento>& target, SceneObjectInstance* instance) {
    auto created = instance->create_pick_memento(0, UINT64_MAX);
    target.reset(static_cast<SceneObjectMemento*>(created.release_ownership()));
}

ChangeSceneryObjectPropertiesCommand::ChangeSceneryObjectPropertiesCommand(Park* owner, std::int32_t index,
                                                                               SceneObjectInstanceChange const* new_change)
    : ParkCommand(owner), change(*new_change), instance_index(index), first_execution(true) {
    set_name("Modify Object");
}

bool ChangeSceneryObjectPropertiesCommand::execute(engine::JobState* job_state) {
    if (!first_execution) {
        if (state_after.get() == nullptr) {
            return false;
        }
        auto* const redone = park->valid_scene_object_instance(instance_index);
        if (redone == nullptr) {
            return false;
        }
        return redone->restore_pick_memento(state_after.get());
    }
    first_execution = false;
    auto* const instance = park->valid_scene_object_instance(instance_index);
    if (instance == nullptr) {
        return false;
    }
    store_memento(state_before, instance);
    auto const previous_flags = instance->flags;
    instance->flags = previous_flags & ~SceneObjectInstanceFlag::placed;
    instance->set_transform(job_state, &change.translation, &change.scale, &change.rotation);
    if ((instance->scene_object->data.flags & scene_object_flags::world_entity) == 0) {
        instance->set_name(change.name);
    }
    instance->set_keep_uniform_scale(change.keep_uniform_scale);
    instance->set_dims_in_tunnel(change.dims_tunnel);
    instance->set_locked(change.locked);
    instance->set_hidden(change.hidden);
    instance->set_placement_mode(change.placement_mode);
    for (std::uint32_t slot = 0; slot != change.colors.size(); ++slot) {
        instance->set_user_color(static_cast<std::int32_t>(slot), change.colors[slot].enabled, change.colors[slot].color);
    }
    auto next_slot = std::uint32_t{0};
    auto fill_remaining = true;
    if (!change.user_texture_paths.empty()) {
        auto last_slot = static_cast<std::uint32_t>(-1);
        for (auto const& path : change.user_texture_paths) {
            ++last_slot;
            instance->set_user_texture(static_cast<std::int32_t>(last_slot), &path);
        }
        fill_remaining = last_slot <= LAST_COMPLETE_SLOT;
        next_slot = last_slot + 1;
    }
    if (fill_remaining) {
        do {
            engine::FilePath empty;
            instance->set_user_texture(static_cast<std::int32_t>(next_slot), &empty);
            ++next_slot;
        } while (next_slot != USER_TEXTURE_SLOT_COUNT);
    }
    auto const kept_placed = has_flag(previous_flags, SceneObjectInstanceFlag::placed);
    instance->set_script_parameters(&change.script_parameters);
    instance->flags = with_flag(instance->flags, SceneObjectInstanceFlag::placed, kept_placed);
    instance->update_transform(job_state);
    park->mark_scene_object_instance_changed(instance);
    store_memento(state_after, instance);
    return true;
}

void ChangeSceneryObjectPropertiesCommand::undo(engine::JobState*) {
    if (state_before.get() == nullptr) {
        return;
    }
    auto* const instance = park->valid_scene_object_instance(instance_index);
    if (instance == nullptr) {
        return;
    }
    instance->restore_pick_memento(state_before.get());
}

engine::IntrusivePointer<NLCommand> ChangeSceneryObjectPropertiesCommand::create(Park* park, std::int32_t instance_index,
                                                                                 SceneObjectInstanceChange const* change) {
    return engine::IntrusivePointer<NLCommand>{new ChangeSceneryObjectPropertiesCommand(park, instance_index, change)};
}
}
