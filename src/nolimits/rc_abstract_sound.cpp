#include "nolimits/rc_sound.hpp"

#include "engine/sound_layer.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/vector.hpp"
#include "nolimits/park.hpp"
#include "nolimits/rc_sound_loading.hpp"
#include "nolimits/settings.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace nolimits {
namespace {
constexpr std::int32_t NO_ENVIRONMENT = -1;

}

struct EnvironmentMix {
    float direct = 0;
    float send = 0;
};

EnvironmentMix RCAbstractSound::zoned_environment_mix() const {
    auto const owner_index = owner->environment_index;
    auto const owner_strength = owner->environment_strength;
    auto const own_index = environment_index;
    if (owner_index == own_index) {
        if (owner_index == NO_ENVIRONMENT) {
            return {};
        }
        return {.direct = std::max(owner_strength, environment_strength), .send = 0};
    }
    if (owner_index != NO_ENVIRONMENT && own_index != NO_ENVIRONMENT) {
        return {.direct = 0, .send = std::max(owner_strength, environment_strength) * 0.9f};
    }
    if (owner_index != NO_ENVIRONMENT) {
        return {.direct = 0.3f * owner_strength, .send = 0.9f * owner_strength};
    }
    return {.direct = 0.5f * environment_strength, .send = 0.9f * environment_strength};
}

EnvironmentMix RCAbstractSound::compute_environment_mix() const {
    switch (environment_mode) {
    case EnvironmentMode::ambient:
        if (owner->environment_index == NO_ENVIRONMENT) {
            return {};
        }
        return {.direct = owner->environment_strength, .send = 0};
    case EnvironmentMode::reverberant: {
        if (owner->environment_index == NO_ENVIRONMENT) {
            return {};
        }
        auto const strength = owner->environment_strength;
        return {.direct = 0.1f * strength, .send = 0.9f * strength};
    }
    case EnvironmentMode::zoned:
        return zoned_environment_mix();
    case EnvironmentMode::dry:
    case EnvironmentMode::unprocessed:
        return {.direct = 1, .send = 0};
    case EnvironmentMode::none:
        break;
    }
    return {};
}

void RCAbstractSound::store_positions(float new_radius, std::size_t count, engine::Vector3<float> const* new_positions) {
    auto const previous_mode = position_mode;
    auto stationary = true;
    if (count == 0) {
        position_mode = SoundPositionMode::none;
        positions = {};
        radius = 0;
    } else if (count == 1) {
        position_mode = SoundPositionMode::point;
        radius = std::fmax(new_radius, 0.0f);
        positions.assign(1, new_positions == nullptr ? engine::Vector3<float>{} : new_positions[0]);
    } else {
        position_mode = SoundPositionMode::path;
        radius = std::fmax(new_radius, 0.0f);
        velocity_reset_pending = true;
        previous_center = {};
        if (new_positions != nullptr) {
            positions.assign(new_positions, new_positions + count);
        } else {
            positions.resize(count);
        }
        stationary = false;
    }
    if (position_mode == previous_mode || play_handle == nullptr) {
        return;
    }
    engine::SoundLayer* lock = nullptr;
    engine::SoundLayer::instance()->set_stationary(lock, play_handle.get(), stationary);
    if (lock != nullptr) {
        lock->unlock();
    }
}

void RCAbstractSound::set_position(std::size_t index, engine::Vector3<float> const& new_position) {
    if (index >= positions.size()) {
        return;
    }
    auto& target = positions[index];
    if (engine::same_vector(target, new_position)) {
        return;
    }
    target = new_position;
    mark_changed(SoundChange::positions);
}

void RCAbstractSound::commit(float time_step, Park const* park, SoundListener const* listener, bool mute, engine::SoundLayer* layer) {
    auto* handle = play_handle.get();
    if (handle == nullptr) {
        return;
    }
    update(time_step, listener);
    auto pending = changes;
    engine::SoundLayer* lock = nullptr;
    if (muted != mute) {
        muted = mute;
        layer->set_gain(lock, handle, mute ? 0.0f : committed_gain);
    }
    auto const pending_change = [&](SoundChange change) { return (pending & static_cast<std::uint16_t>(change)) != 0; };
    if (pending != 0) {
        if (pending_change(SoundChange::positions)) {
            layer->set_position(lock, handle, position);
        }
        if (pending_change(SoundChange::pitch)) {
            layer->set_pitch(lock, handle, pitch);
        }
        if (pending_change(SoundChange::velocity) && position_mode == SoundPositionMode::path) {
            layer->set_velocity(lock, handle, velocity);
        }
        if ((pending_change(SoundChange::positions) || pending_change(SoundChange::environment_mode)) && environment_mode == EnvironmentMode::zoned) {
            auto index = NO_ENVIRONMENT;
            auto strength = 0.0f;
            auto new_strength = 0.0f;
            if (park != nullptr && park->find_sound_environment(1, position, index, strength)) {
                auto const scaled = strength * 0.125f;
                new_strength = scaled > 0 ? std::fmin(scaled, 1.0f) : 0.0f;
            }
            if (index != environment_index || new_strength != environment_strength) {
                environment_index = index;
                environment_strength = new_strength;
                pending |= static_cast<std::uint16_t>(SoundChange::environment);
            }
        }
        if (!muted && pending_change(SoundChange::gain)) {
            layer->set_gain(lock, handle, committed_gain);
        }
        if (pending_change(SoundChange::relative)) {
            layer->set_relative(lock, handle, relative);
        }
        if (pending_change(SoundChange::environment) || pending_change(SoundChange::environment_mode) ||
            pending_change(SoundChange::listener_environment)) {
            auto const mix = compute_environment_mix();
            if (mix.direct != environment_mix.x || mix.send != environment_mix.y || mix.send != environment_mix.z) {
                environment_mix = {.x = mix.direct, .y = mix.send, .z = mix.send};
                if (settings()->sound_eax) {
                    layer->set_environment_mix(lock, handle, mix.direct, mix.send, mix.send);
                }
            }
        }
    }
    if (state != SoundState::none) {
        if (restart) {
            layer->stop(lock, handle);
            restart = false;
            playback = SoundPlayback::idle;
        }
        switch (state) {
        case SoundState::playing:
            if (playback != SoundPlayback::fading_in) {
                layer->play(lock, handle, false);
                playback = SoundPlayback::playing;
            }
            state = SoundState::none;
            break;
        case SoundState::fading_in:
            if (playback != SoundPlayback::fading_in) {
                playback = SoundPlayback::fading_in;
                layer->play(lock, handle, true);
            }
            state = SoundState::none;
            break;
        case SoundState::stopped:
            playback = SoundPlayback::idle;
            layer->stop(lock, handle);
            state = SoundState::none;
            break;
        case SoundState::fading_out:
            if (gain != target_gain && layer->is_playing(handle)) {
                break;
            }
            playback = SoundPlayback::idle;
            layer->stop(lock, handle);
            fade_rate = 0;
            state = SoundState::none;
            break;
        default:
            break;
        }
    }
    changes = 0;
    if (lock != nullptr) {
        lock->unlock();
    }
}

void RCAbstractSound::set_start_position_locked(bool locked) {
    if (start_position_locked == locked) {
        return;
    }
    start_position_locked = locked;
    if (play_handle == nullptr) {
        return;
    }
    engine::SoundLayer* lock = nullptr;
    engine::SoundLayer::instance()->set_start_position_locked(lock, play_handle.get(), locked);
    if (lock != nullptr) {
        lock->unlock();
    }
}

RCAbstractSound::~RCAbstractSound() = default;

RCAbstractSound::RCAbstractSound(RCSoundOption const* options, std::shared_ptr<RCSoundLayer::Impl> const& owning_layer,
                                     engine::SoundPlayHandle* handle, float initial_volume)
    : owner(owning_layer) {
    play_handle = engine::IntrusivePointer<engine::SoundPlayHandle>::retained(handle);
    pitch = 1;
    environment_mix = {.x = 0, .y = 0, .z = 0};
    environment_index = NO_ENVIRONMENT;
    changes = 3;
    flags = options[0];
    environment_mode = EnvironmentMode::none;
    start_position_locked = false;
    velocity.z = 0;
    radius = 0;
    position = {.x = 0, .y = 0, .z = 0};
    previous_center = {.x = 0, .y = 0, .z = 0};
    velocity.x = 0;
    velocity.y = 0;
    state = SoundState::none;
    restart = false;
    relative = false;
    velocity_reset_pending = false;
    muted = false;
    position_mode = SoundPositionMode::none;
    committed_gain = initial_volume;
    gain = initial_volume;
    target_gain = initial_volume;
    fade_rate = 0;
    environment_strength = 0;
    playback = SoundPlayback::idle;
    if (play_handle == nullptr) {
        return;
    }
    auto* const layer = engine::SoundLayer::instance();
    engine::SoundLayer* lock = nullptr;
    try {
        layer->set_distance_attenuation(lock, play_handle.get(), 1.0f, 0.001f);
        layer->set_start_position_locked(lock, play_handle.get(), start_position_locked);
        layer->set_gain(lock, play_handle.get(), initial_volume);
        layer->set_music(lock, play_handle.get(), has_flag(options[0], RCSoundOption::stereo));
    } catch (...) {
        if (lock != nullptr) {
            lock->unlock();
        }
        throw;
    }
    if (lock != nullptr) {
        lock->unlock();
    }
}

void RCAbstractSound::unlock_start_position() {
    if (!start_position_locked) {
        return;
    }
    start_position_locked = false;
    if (play_handle == nullptr) {
        return;
    }
    auto* const layer = engine::SoundLayer::instance();
    engine::SoundLayer* lock = nullptr;
    layer->set_start_position_locked(lock, play_handle.get(), false);
    if (lock != nullptr) {
        lock->unlock();
    }
}
}
