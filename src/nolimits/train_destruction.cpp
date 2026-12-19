#include "nolimits/train.hpp"

#include "engine/allege.hpp"
#include "engine/entity.hpp"
#include "engine/game_object.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/roll_thing_objects.hpp"
#include "nolimits/track_range.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <vector>

namespace nolimits {
namespace {
void clear_train_pointers(auto& pointers) {
    for (auto& entry : pointers) {
        entry->train = nullptr;
    }
}
}

void RollThing::release_scene_objects() {
    for (auto const& entry : rendered_objects) {
        entry.object->remove_from_octree();
        entry.object->set_entity_message_delegate(nullptr, true);
    }
    rendered_objects.clear();
    wheel_animations.clear();
    mark_changed(RollThingChange::placement);
    mark_changed(RollThingChange::render_pending);
    view_points.clear();
    restraint_animations.clear();
    harness_objects_animated = false;
}

RollThing::~RollThing() {
    release_scene_objects();
}

void NLTrain::reset_sounds() {
    rolling_sound.reset();
    onboard_rolling_sound.reset();
    wind_sound.reset();
    onboard_wind_sound.reset();
    anti_rollback_sound.reset();
    braking_sound.reset();
    braking_sound_playing = false;
    last_sound_group_index = 0;
    sound_groups.clear();
}

void NLTrain::release_sounds_and_scene_objects() {
    for (auto& texture : wheel_textures) {
        texture.reset();
    }
    wheel_texture_level = 0;
    for (auto const& car : cars) {
        car->release_scene_objects();
    }
    for (auto const& gear : gears) {
        gear->release_scene_objects();
    }
}

NLTrain::~NLTrain() {
    ASSERT(owner_coaster == nullptr);
    reset_sounds();
    release_sounds_and_scene_objects();
    clear_train_pointers(cars);
    clear_train_pointers(gears);
    flyer_untilting_sound.reset();
    flyer_tilting_sound.reset();
    onboard_streamed_sound.reset();
    harness_opening_sound.reset();
    harness_closing_sound.reset();
    cars.clear();
    gears.clear();
}
}
