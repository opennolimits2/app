#include "nolimits/switch_sounds.hpp"

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/vector.hpp"
#include "nolimits/foot_step_sound_loading.hpp"
#include "nolimits/main.hpp"
#include "nolimits/park.hpp"
#include "nolimits/rc_sound.hpp"
#include "nolimits/rc_sound_loading.hpp"
#include "nolimits/sound_reference.hpp"
#include "nolimits/switch_track_device.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace nolimits {
namespace {
constexpr float SWITCH_SOUND_VOLUME = 0.7f;
constexpr float SWITCH_SOUND_REFERENCE_DISTANCE = 1.0f;
constexpr float SWITCH_SOUND_ROLLOFF_FACTOR = 1.0f;
constexpr float MOTOR_SOUND_VOLUME = 0.7f;
constexpr float MOTOR_SOUND_REFERENCE_DISTANCE = 1.5f;
constexpr float MOTOR_SOUND_MAXIMUM_DISTANCE = 4.0f;
constexpr RCSoundOption plain_sound_options = {};
constexpr RCSoundOption extension_search_options = RCSoundOption::search_extension;

}

void SoundReference::prepare_switch_sound() const {
    auto* const prepared = sound.get();
    if (prepared == nullptr) {
        return;
    }
    prepared->set_distance_range(SWITCH_SOUND_REFERENCE_DISTANCE, 2.0f);
    if (prepared->environment_mode != EnvironmentMode::zoned) {
        prepared->environment_mode = EnvironmentMode::zoned;
        prepared->mark_changed(SoundChange::environment_mode);
    }
    prepared->set_start_position_locked(false);
}

void SoundReference::place_zoned_at(engine::Vector3<float> const& position) const {
    auto* const placed = sound.get();
    if (placed == nullptr) {
        return;
    }
    if (position.x != placed->position.x || position.y != placed->position.y || position.z != placed->position.z) {
        placed->position = position;
        placed->mark_changed(SoundChange::positions);
    }
    if (placed->environment_mode == EnvironmentMode::zoned) {
        return;
    }
    placed->environment_mode = EnvironmentMode::zoned;
    placed->mark_changed(SoundChange::environment_mode);
}

SwitchSounds::SwitchSounds(engine::JobState* job) {
    {
        auto* const layer = RCSoundLayer::instance();
        engine::FilePath const path("base:data/sounds/coaster/wheels_over_track_breakA.wav");
        RCSoundOption const options = plain_sound_options;
        references[0].sound = layer->load_sound(job, &path, &options, SWITCH_SOUND_VOLUME, SWITCH_SOUND_REFERENCE_DISTANCE,
                                                           SWITCH_SOUND_ROLLOFF_FACTOR);
    }
    {
        auto* const layer = RCSoundLayer::instance();
        engine::FilePath const path("base:data/sounds/coaster/wheels_over_track_breakB.wav");
        RCSoundOption const options = plain_sound_options;
        references[1].sound = layer->load_sound(job, &path, &options, SWITCH_SOUND_VOLUME, SWITCH_SOUND_REFERENCE_DISTANCE,
                                                           SWITCH_SOUND_ROLLOFF_FACTOR);
    }
    references[0].prepare_switch_sound();
    references[1].prepare_switch_sound();
}

void SwitchTrackDevice::create_sounds(engine::JobState* job, engine::Vector3<float> const& position) {
    {
        auto* const layer = RCSoundLayer::instance();
        engine::FilePath const path("base:data/sounds/coaster/switchtrack_loop.wav");
        RCSoundOption const options = plain_sound_options;
        auto loaded = layer->load_ambient_sound_with_maximum_distance(job, &path, &options, 0.25f, 6.0f,
                                                                      10.0f);
        running_sound.install(std::move(loaded));
    }
    running_sound.place_zoned_at(position);
    {
        auto* const layer = RCSoundLayer::instance();
        engine::FilePath const path("base:data/sounds/coaster/Electric Motor Start_mono_norm");
        RCSoundOption const options = extension_search_options;
        auto loaded = layer->load_sound_with_maximum_distance(job, &path, &options, MOTOR_SOUND_VOLUME, MOTOR_SOUND_REFERENCE_DISTANCE,
                                                              MOTOR_SOUND_MAXIMUM_DISTANCE);
        start_sound.install(std::move(loaded));
    }
    start_sound.place_zoned_at(position);
    {
        auto* const layer = RCSoundLayer::instance();
        engine::FilePath const path("base:data/sounds/coaster/Electric Motor Stop_mono_norm");
        RCSoundOption const options = extension_search_options;
        auto loaded = layer->load_sound_with_maximum_distance(job, &path, &options, MOTOR_SOUND_VOLUME, MOTOR_SOUND_REFERENCE_DISTANCE,
                                                              MOTOR_SOUND_MAXIMUM_DISTANCE);
        stop_sound.install(std::move(loaded));
    }
    stop_sound.place_zoned_at(position);
}

void SwitchSounds::place(engine::Matrix4x3rm<double> const& frame) const {
    engine::Vector3<float> const position = {
        .x = static_cast<float>(frame.rows[0][3]), .y = static_cast<float>(frame.rows[1][3]), .z = static_cast<float>(frame.rows[2][3])};
    references[0].set_position(position);
    references[1].set_position(position);
}

SwitchSounds::~SwitchSounds() {
    references[0].reset();
    references[1].reset();
}
}
