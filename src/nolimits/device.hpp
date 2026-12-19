#pragma once

#include "engine/entity.hpp"
#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/sound_reference.hpp"
#include "engine/vector.hpp"
#include "nolimits/car.hpp"
#include "nolimits/section.hpp"
#include "nolimits/track_slot_build.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct GameObject;
struct JobState;

}

namespace nolimits {

double longest_animation_time(std::vector<engine::IntrusivePointer<engine::GameObject>> const& scene_objects);
void apply_animation_time(std::vector<engine::IntrusivePointer<engine::GameObject>> const& objects, double time);

using DevicePositions = std::vector<engine::Vector3<float>>;

struct Device {
    virtual ~Device();
    virtual void release_scene_objects();
    virtual void set_sound_positions(std::size_t count, engine::Vector3<float> const* positions);
    virtual void create_scene_objects(engine::JobState* unused_job);
    virtual void release_sounds();
    virtual void update(float time_step);
    virtual void update_scene_objects();

    std::vector<engine::IntrusivePointer<engine::GameObject>> scene_objects;

    static bool& coasters_started();

    void add_scene_object(engine::GameObject* object);

protected:
    static void restart_sound(SoundReference const& reference);
};

enum class DeviceDirection {
    off,
    forward,
    backward,
};

enum class DeviceSlot {
    none,
    first,
    second,
};

enum class DeviceMotion {
    idle,
    decreasing,
    increasing,
};

}
