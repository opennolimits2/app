#pragma once

#include "engine/file_path.hpp"
#include "engine/foot_step_sound.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"
#include "nolimits/environment_mode.hpp"
#include "nolimits/rc_sound_layer.hpp"
#include "nolimits/rc_sound_option.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/sound_listener.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <typeinfo>
#include <vector>

namespace engine {

struct JobState;
struct SoundLayer;
struct SoundPlayHandle;

}

namespace nolimits {

struct EnvironmentMix;
struct Park;

enum class SoundState {
    none,
    playing,
    fading_in,
    stopped,
    fading_out,
};

enum class SoundChange {
    positions = 1u << 0,
    gain = 1u << 1,
    pitch = 1u << 2,
    environment = 1u << 3,
    environment_mode = 1u << 4,
    listener_environment = 1u << 5,
    relative = 1u << 6,
    velocity = 1u << 7,
};

enum class SoundPositionMode {
    none,
    path,
    point,
};

enum class SoundPlayback {
    idle,
    playing,
    fading_in,
};

struct RCMultiambientSound;

struct RCAbstractSound {
    std::shared_ptr<RCSoundLayer::Impl> owner;
    engine::IntrusivePointer<engine::SoundPlayHandle> play_handle;
    std::vector<engine::Vector3<float>> positions;
    engine::Vector3<float> position;
    engine::Vector3<float> previous_center;
    engine::Vector3<float> velocity;
    float radius = 0;
    float committed_gain = 0;
    float gain = 0;
    float target_gain = 0;
    float pitch = 0;
    engine::Vector3<float> environment_mix;
    float fade_rate = 0;
    float environment_strength = 0;
    std::int32_t environment_index = 0;
    std::uint16_t changes = 0;
    RCSoundOption flags = {};
    EnvironmentMode environment_mode = EnvironmentMode::none;
    bool start_position_locked = false;
    SoundPlayback playback = SoundPlayback::idle;
    bool relative = false;
    bool velocity_reset_pending = false;
    bool muted = false;
    SoundPositionMode position_mode = SoundPositionMode::none;
    SoundState state = SoundState::none;
    bool restart = false;

    RCAbstractSound(RCSoundOption const* options, std::shared_ptr<RCSoundLayer::Impl> const& owning_layer, engine::SoundPlayHandle* handle,
                      float initial_volume);
    virtual ~RCAbstractSound();
    virtual void update(float time_step, SoundListener const* listener) = 0;
    void stop(float fade_time);
    void store_positions(float new_radius, std::size_t count, engine::Vector3<float> const* new_positions);
    void set_position(std::size_t index, engine::Vector3<float> const& new_position);
    void commit(float time_step, Park const* park, SoundListener const* listener, bool mute, engine::SoundLayer* layer);
    void set_start_position_locked(bool locked);

    void mark_changed(SoundChange change) {
        changes |= static_cast<std::uint16_t>(change);
    }

    bool has_changed(SoundChange change) const {
        return (changes & static_cast<std::uint16_t>(change)) != 0;
    }

    void set_pitch(float new_pitch) {
        if (new_pitch == pitch) {
            return;
        }
        pitch = new_pitch;
        mark_changed(SoundChange::pitch);
    }
    EnvironmentMix compute_environment_mix() const;
    void unlock_start_position();

private:
    EnvironmentMix zoned_environment_mix() const;
};

struct RCSound : RCAbstractSound {
    std::shared_ptr<RCMultiambientSound> source;
    double duration = 0;
    float volume = 0;
    float reference_distance = 0;
    float rolloff_factor = 0;

    RCSound(RCSoundOption const* options, std::shared_ptr<RCSoundLayer::Impl> const& owning_layer, engine::SoundPlayHandle* handle,
              float initial_volume);
    ~RCSound() override;
    void update(float time_step, SoundListener const* listener) override;
    void play(float fade_time);
    void fade_volume(float new_volume, float fade_time);
    void set_distance_attenuation(float new_reference_distance, float new_rolloff_factor);
    void set_distance_range(float new_reference_distance, float maximum_distance);
    float child_level(SoundListener const& listener, float& direction) const;
    void move_sound_to(engine::Vector3<float> const& target);
    void set_sound_position(float x, float y, float z);
    void zone_environment();

    void set_volume(float new_volume) {
        if (volume == new_volume) {
            return;
        }
        volume = new_volume;
        target_gain = new_volume;
        mark_changed(SoundChange::gain);
    }

    void start_immediately() {
        if (state == SoundState::stopped) {
            restart = true;
        }
        state = SoundState::playing;
        fade_rate = 0;
        gain = volume;
        target_gain = volume;
    }

    void stop_immediately() {
        state = SoundState::stopped;
        restart = false;
    }

    void start_fading_in_at_full_gain() {
        if (state == SoundState::stopped) {
            restart = true;
        }
        state = SoundState::fading_in;
        fade_rate = 0;
        gain = volume;
        target_gain = volume;
    }

    void start_fading_in() {
        if (state == SoundState::stopped) {
            restart = true;
        }
        state = SoundState::fading_in;
        fade_rate = 0;
        gain = volume;
    }

    void set_volume_and_playback(float new_volume) {
        if (new_volume == volume) {
            return;
        }
        if (new_volume <= 0) {
            stop_immediately();
        } else if (volume <= 0) {
            start_fading_in();
        }
        volume = new_volume;
        target_gain = new_volume;
        mark_changed(SoundChange::gain);
    }
    engine::Vector3<float> path_center() const;
    engine::Vector3<float> point_position(SoundListener const& listener) const;
    engine::Vector3<float> path_position(SoundListener const& listener) const;
};

struct RCMultiambientSound : RCAbstractSound {
    engine::FilePath path;
    std::vector<std::weak_ptr<RCSound>> children;

    RCMultiambientSound(std::shared_ptr<RCSoundLayer::Impl> const& owning_layer, engine::SoundPlayHandle* handle, engine::FilePath const* source_path,
                          RCSoundOption const* options);
    void update(float time_step, SoundListener const* listener) override;
    void remove_expired_children();
};

std::shared_ptr<RCSound> make_rc_sound(RCSoundOption const* options, std::shared_ptr<RCSoundLayer::Impl> const& owning_layer,
                                         engine::SoundPlayHandle* handle, std::shared_ptr<RCMultiambientSound> const& source, float volume,
                                         float reference_distance, float rolloff_factor, double duration);

}
