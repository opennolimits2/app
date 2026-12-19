#include "nolimits/rc_sound.hpp"

#include "engine/intersection.hpp"
#include "engine/scalar_math.hpp"
#include "engine/sound_layer.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/vector.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/park.hpp"
#include "nolimits/streamed_sound_wrapper.hpp"
#include "nolimits/train.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>

namespace nolimits {
namespace {
constexpr float SHORTEST_FADE_TIME = 0x1p-22f;
constexpr float LISTENER_OFFSET = 0.01f;

engine::Vector3<float> listener_forward(SoundListener const& listener) {
    auto const& rows = listener.inverse_orientation.rows;
    return {.x = rows[0][2], .y = rows[1][2], .z = rows[2][2]};
}

engine::Vector3<float> position_behind_listener(SoundListener const& listener) {
    auto const forward = listener_forward(listener);
    auto const forward_length = engine::length(forward);
    engine::Vector3<float> offset;
    if (!(forward_length < engine::small_magnitude_bound)) {
        auto const inverse = 1 / forward_length;
        offset = {
            .x = forward.x * inverse * -LISTENER_OFFSET,
            .y = forward.y * inverse * -LISTENER_OFFSET,
            .z = inverse * forward.z * -LISTENER_OFFSET,
        };
    }
    return offset + listener.position;
}

}

float RCSound::child_level(SoundListener const& listener, float& direction) const {
    auto const offset = listener.position - position;
    auto const distance = std::sqrt(offset.x * offset.x + offset.y * offset.y + offset.z * offset.z);
    auto measured = 0.0f;
    direction = 0;
    if (!(distance < SHORTEST_FADE_TIME)) {
        direction = offset.z * (1 / distance);
        measured = distance;
    }
    auto const reference = reference_distance;
    auto const clamped = measured < reference ? reference : measured;
    if (clamped <= reference) {
        return engine::unit_clamped(committed_gain);
    }
    auto const denominator = rolloff_factor * (clamped - reference) + reference;
    if (denominator >= SHORTEST_FADE_TIME) {
        return engine::unit_clamped(committed_gain * (reference / denominator));
    }
    return engine::unit_clamped(committed_gain);
}

engine::Vector3<float> RCSound::point_position(SoundListener const& listener) const {
    auto const point = positions[0];
    auto const radius_squared = radius * radius;
    if (!(engine::squared_distance(point, listener.position) <= radius_squared)) {
        return point;
    }
    auto const forward = listener_forward(listener);
    auto const forward_length = engine::length(forward);
    engine::Vector3<float> offset;
    if (!(forward_length < engine::small_magnitude_bound)) {
        auto const inverse = 1 / forward_length;
        offset = {
            .x = inverse * -forward.x * LISTENER_OFFSET,
            .y = inverse * -forward.y * LISTENER_OFFSET,
            .z = inverse * -forward.z * LISTENER_OFFSET,
        };
    }
    return {
        .x = listener.position.x + offset.x,
        .y = offset.y + listener.position.y,
        .z = offset.z + listener.position.z,
    };
}

engine::Vector3<float> RCSound::path_position(SoundListener const& listener) const {
    auto const count = positions.size();
    if (count < 2) {
        return position_behind_listener(listener);
    }
    auto const radius_squared = radius * radius;
    auto inside = true;
    auto best_distance = 0.0f;
    engine::Vector3<float> candidate;
    for (std::size_t index = 0; index + 1 < count; ++index) {
        auto const& start = positions[index];
        auto const& end = positions[index + 1];
        auto const direction = end - start;
        auto parameter = 0.0f;
        auto const distance = engine::squared_distance_to_segment(listener.position, start, direction, parameter);
        if (index != 0 && !(distance < best_distance)) {
            continue;
        }
        candidate = direction * parameter + start;
        best_distance = distance;
        if (radius_squared <= 0) {
            inside = false;
            continue;
        }
        if (distance <= radius_squared) {
            inside = true;
            continue;
        }
        auto const toward_listener = listener.position - candidate;
        auto const toward_length = engine::length(toward_listener);
        if (!(toward_length >= engine::small_magnitude_bound)) {
            inside = true;
            continue;
        }
        inside = false;
        candidate = candidate + toward_listener * (1 / toward_length) * radius;
    }
    if (!inside && !(engine::squared_distance(candidate, listener.position) <= radius_squared)) {
        return candidate;
    }
    return position_behind_listener(listener);
}

engine::Vector3<float> RCSound::path_center() const {
    auto sum = positions[0];
    for (std::size_t index = 1; index < positions.size(); ++index) {
        sum = sum + positions[index];
    }
    auto const inverse_count = 1 / static_cast<float>(positions.size());
    return {.x = sum.x * inverse_count, .y = sum.y * inverse_count, .z = inverse_count * sum.z};
}

void RCSound::play(float fade_time) {
    if (state == SoundState::stopped) {
        restart = true;
    }
    state = SoundState::fading_in;
    if (fade_time >= SHORTEST_FADE_TIME) {
        fade_rate = 1.0f / fade_time;
        gain = 0;
        target_gain = volume;
        return;
    }
    fade_rate = 0;
    gain = volume;
    target_gain = volume;
}

void RCAbstractSound::stop(float fade_time) {
    if (state == SoundState::stopped) {
        restart = true;
    }
    if (fade_time >= SHORTEST_FADE_TIME) {
        fade_rate = 1.0f / fade_time;
        state = SoundState::fading_out;
        target_gain = 0;
        return;
    }
    fade_rate = 0;
    state = SoundState::stopped;
}

void RCSound::update(float time_step, SoundListener const* listener) {
    if (fade_rate == 0) {
        gain = target_gain;
    } else if (gain < target_gain) {
        gain = time_step * fade_rate + gain;
        if (gain >= target_gain) {
            gain = target_gain;
            fade_rate = 0;
        }
    } else if (!(gain <= target_gain)) {
        gain = gain - time_step * fade_rate;
        if (gain <= target_gain) {
            gain = target_gain;
            fade_rate = 0;
        }
    }
    if (gain != committed_gain) {
        committed_gain = gain;
        mark_changed(SoundChange::gain);
    }
    if (position_mode == SoundPositionMode::point) {
        auto const new_position = point_position(*listener);
        if (!engine::same_vector(new_position, position)) {
            position = new_position;
            mark_changed(SoundChange::positions);
        }
        return;
    }
    if (position_mode != SoundPositionMode::path) {
        return;
    }
    auto const new_position = path_position(*listener);
    auto const center = path_center();
    engine::Vector3<float> new_velocity;
    if (velocity_reset_pending) {
        velocity_reset_pending = false;
        previous_center = center;
    } else if (time_step >= SHORTEST_FADE_TIME) {
        new_velocity = (center - previous_center) / time_step;
        previous_center = center;
    }
    if (!engine::same_vector(new_position, position)) {
        position = new_position;
        mark_changed(SoundChange::positions);
    }
    if (!engine::same_vector(new_velocity, velocity)) {
        velocity = new_velocity;
        mark_changed(SoundChange::velocity);
    }
}

void RCSound::fade_volume(float new_volume, float fade_time) {
    if (volume != new_volume) {
        volume = new_volume;
        target_gain = new_volume;
        mark_changed(SoundChange::gain);
    }
    fade_rate = fade_time >= SHORTEST_FADE_TIME ? 1.0f / fade_time : 0.0f;
}

void RCSound::set_distance_attenuation(float new_reference_distance, float new_rolloff_factor) {
    if (reference_distance == new_reference_distance && rolloff_factor == new_rolloff_factor) {
        return;
    }
    reference_distance = new_reference_distance;
    rolloff_factor = new_rolloff_factor;
    if (play_handle == nullptr) {
        return;
    }
    engine::SoundLayer* lock = nullptr;
    engine::SoundLayer::instance()->set_distance_attenuation(lock, play_handle.get(), new_reference_distance, new_rolloff_factor);
    if (lock != nullptr) {
        lock->unlock();
    }
}

void RCSound::set_distance_range(float new_reference_distance, float maximum_distance) {
    auto rolloff = std::numeric_limits<float>::max();
    if (!(maximum_distance <= new_reference_distance)) {
        rolloff = new_reference_distance / (maximum_distance - new_reference_distance);
    }
    set_distance_attenuation(new_reference_distance, rolloff);
}

void StreamedSoundWrapper::fade_gain(float new_gain, float fade_time) {
    mutex.lock();
    gain = new_gain;
    auto* target = sound.get();
    auto const scaled = volume * new_gain;
    if (target->volume != scaled) {
        target->volume = scaled;
        target->target_gain = scaled;
        target->mark_changed(SoundChange::gain);
    }
    target->fade_rate = fade_time >= SHORTEST_FADE_TIME ? 1.0f / fade_time : 0.0f;
    mutex.unlock();
}

void RCMultiambientSound::update(float time_step, SoundListener const* listener) {
    this->gain = 0;
    std::shared_ptr<RCSound> loudest;
    auto any_fading_in = false;
    auto any_playing = false;
    auto all_stopped = true;
    auto sum_x = 0.0f;
    auto sum_y = 0.0f;
    auto sum_z = 0.0f;
    auto total_weight = 0.0f;
    auto best_weight = 0.0f;
    for (auto remaining = children.size(); remaining != 0; --remaining) {
        auto const entry = children.begin() + static_cast<std::ptrdiff_t>(remaining - 1);
        auto const child = entry->lock();
        if (child == nullptr) {
            children.erase(entry);
            continue;
        }
        auto const state = child->state;
        if (state == SoundState::stopped) {
            child->playback = SoundPlayback::idle;
        } else {
            auto updating = true;
            switch (state) {
            case SoundState::fading_in:
                child->playback = SoundPlayback::fading_in;
                break;
            case SoundState::playing:
                child->playback = SoundPlayback::playing;
                break;
            default:
                updating = child->playback != SoundPlayback::idle;
                break;
            }
            if (updating) {
                child->update(time_step, listener);
                if (child->state == SoundState::fading_out && child->gain == 0) {
                    child->state = SoundState::stopped;
                    child->playback = SoundPlayback::idle;
                } else {
                    auto direction = 0.0f;
                    auto const level = child->child_level(*listener, direction);
                    auto const weight = direction > 0 ? engine::unit_clamped((direction * -0.5f + 1.0f) * level) : level;
                    if (weight > best_weight) {
                        loudest = child;
                        best_weight = weight;
                    }
                    auto const weighted_x = child->position.x * weight;
                    auto const weighted_y = child->position.y * weight;
                    auto const weighted_z = weight * child->position.z;
                    sum_x = sum_x + weighted_x;
                    sum_y = sum_y + weighted_y;
                    sum_z = sum_z + weighted_z;
                    total_weight = total_weight + weight;
                    this->gain = weight * weight + this->gain;
                }
            }
        }
        any_fading_in = any_fading_in || child->state == SoundState::fading_in;
        any_playing = any_playing || child->state == SoundState::playing;
        all_stopped = all_stopped && child->state == SoundState::stopped;
        if (child->state != SoundState::fading_out) {
            child->state = SoundState::none;
        }
    }
    if (any_fading_in) {
        this->state = SoundState::fading_in;
    } else if (any_playing) {
        this->state = SoundState::playing;
    } else if (all_stopped) {
        this->state = SoundState::stopped;
    }
    if (total_weight >= SHORTEST_FADE_TIME) {
        engine::Vector3<float> const center = {.x = sum_x / total_weight, .y = sum_y / total_weight, .z = sum_z / total_weight};
        if (!engine::same_vector(center, this->position)) {
            this->position = center;
            this->mark_changed(SoundChange::positions);
        }
    }
    auto gain = this->gain;
    if (gain > 0) {
        gain = std::sqrt(gain);
        this->gain = gain;
        if (gain > 1) {
            this->gain = 1;
            gain = 1;
        }
    }
    if (loudest != nullptr && loudest->environment_mode != this->environment_mode) {
        this->environment_mode = loudest->environment_mode;
        this->mark_changed(SoundChange::environment_mode);
    }
    if (gain != this->committed_gain) {
        this->committed_gain = gain;
        this->mark_changed(SoundChange::gain);
    }
}

void RCSound::move_sound_to(engine::Vector3<float> const& target) {
    if (target.x != position.x || target.y != position.y || target.z != position.z) {
        position = target;
        changes |= static_cast<std::uint16_t>(SoundChange::positions);
    }
}

void RCSound::set_sound_position(float x, float y, float z) {
    if (position.x != x || position.y != y || position.z != z) {
        position = {.x = x, .y = y, .z = z};
        mark_changed(SoundChange::positions);
    }
}

RCSound::RCSound(RCSoundOption const* options, std::shared_ptr<RCSoundLayer::Impl> const& owning_layer, engine::SoundPlayHandle* handle,
                     float initial_volume)
    : RCAbstractSound(options, owning_layer, handle, initial_volume) {}

RCSound::~RCSound() {
    if (source != nullptr) {
        source->remove_expired_children();
    }
    owner->remove_expired_sounds();
}

std::shared_ptr<RCSound> make_rc_sound(RCSoundOption const* options, std::shared_ptr<RCSoundLayer::Impl> const& owning_layer,
                                         engine::SoundPlayHandle* handle, std::shared_ptr<RCMultiambientSound> const& source, float volume,
                                         float reference_distance, float rolloff_factor, double duration) {
    RCSoundOption const copied_options = options[0];
    auto result = std::make_shared<RCSound>(&copied_options, owning_layer, handle, volume);
    auto* const created = result.get();
    created->source = source;
    created->duration = duration;
    created->reference_distance = reference_distance;
    created->rolloff_factor = rolloff_factor;
    created->volume = volume;
    if (created->play_handle == nullptr) {
        return result;
    }
    auto* const layer = engine::SoundLayer::instance();
    engine::SoundLayer* lock = nullptr;
    try {
        layer->set_distance_attenuation(lock, created->play_handle.get(), reference_distance, rolloff_factor);
    } catch (...) {
        if (lock != nullptr) {
            lock->unlock();
        }
        throw;
    }
    if (lock != nullptr) {
        lock->unlock();
    }
    return result;
}

void RCSound::zone_environment() {
    if (environment_mode == EnvironmentMode::zoned) {
        return;
    }
    environment_mode = EnvironmentMode::zoned;
    mark_changed(SoundChange::environment_mode);
}
}
