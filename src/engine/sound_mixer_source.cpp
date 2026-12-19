#include "engine/sound_mixer_source.hpp"

#include "engine/mutex_scope.hpp"
#include "engine/scalar_math.hpp"
#include "engine/sound_mixer.hpp"
#include "engine/sound_mixer_buffer.hpp"
#include "engine/sound_mixer_filter.hpp"

#include <cfloat>
#include <cmath>
#include <cstdint>
#include <memory>

namespace engine {
namespace {
constexpr auto EPSILON = 0x1p-22f;

constexpr auto SPEED_OF_SOUND = 343.3f;
}

SoundMixerSource::SoundMixerSource(std::weak_ptr<SoundMixer> const& owner, float rate) {
    mixer = owner;
    left_filter.enabled = false;
    left_filter.feed_forward[0] = 1.0f;
    left_filter.feed_forward[1] = 0.0f;
    left_filter.feed_forward[2] = 0.0f;
    left_filter.feedback = {};
    left_filter.input_history = {};
    left_filter.output_history = {};
    right_filter.enabled = false;
    right_filter.feed_forward[0] = 1.0f;
    right_filter.feed_forward[1] = 0.0f;
    right_filter.feed_forward[2] = 0.0f;
    right_filter.feedback = {};
    right_filter.input_history = {};
    right_filter.output_history = {};
    mixer_sample_rate = rate;
    priority = 0;
    pitch = 1.0f;
    doppler_pitch = 1.0f;
    reference_distance = 1.0f;
    rolloff_factor = 1.0f;
    maximum_distance = FLT_MAX;
    gain = 1.0f;
    environment_send = 0.0f;
    sample_position = 0;
    sample_fraction = 0;
    queue_position = 0;
    velocity = {};
    position = {};
    playing = false;
    paused = false;
    looping = false;
    mode = SoundBufferMode::none;
    stereo = false;
    auto const locked = owner.lock();
    auto* const target = locked.get();
    if (target == nullptr) {
        return;
    }
    MutexScope const scope(target->mutex);
    target->sources.emplace_back(this);
    target->sources_changed = true;
    update_pan(target);
    update_doppler();
}

SoundMixerSource::~SoundMixerSource() {
    if (auto const locked = mixer.lock(); locked != nullptr) {
        MutexScope const scope(locked->mutex);
        std::erase(locked->sources, this);
        locked->sources_changed = true;
        queue.clear();
        static_buffer.reset();
    }
    queue.clear();
}

void SoundMixerSource::update_doppler() {
    auto const& listener_distance_vector = position;
    auto square = listener_distance_vector[1] * listener_distance_vector[1];
    auto const negated = -listener_distance_vector[1];
    auto radial = velocity[1] * negated;
    square = listener_distance_vector[0] * listener_distance_vector[0] + square;
    square = listener_distance_vector[2] * listener_distance_vector[2] + square;
    auto const distance = std::sqrt(square);
    radial = -velocity[0] * listener_distance_vector[0] + radial;
    radial = -velocity[2] * listener_distance_vector[2] + radial;
    auto const scaled = radial * FLT_MAX;
    auto const normalized = radial / distance;
    auto const approach = !(distance >= EPSILON) ? scaled : normalized;
    auto const limited = propagating_minimum(approach, SPEED_OF_SOUND);
    auto const denominator = SPEED_OF_SOUND - limited;
    auto result = pitch;
    if (denominator >= EPSILON) {
        result = result * (SPEED_OF_SOUND / denominator);
    }
    doppler_pitch = result;
}

void SoundMixerSource::update_pan(SoundMixer const* owner) {
    float left_gain = 1.0f;
    float right_gain = 1.0f;
    float scale;
    if (stereo) {
        auto limited = std::fmin(gain, 1.0f);
        limited = gain > 0.0f ? limited : 0.0f;
        auto const volume = owner->master_volume * limited;
        auto const bounded = std::fmin(volume, 1.0f);
        scale = volume > 0.0f ? bounded : 0.0f;
    } else {
        auto const x = position[0];
        auto const y = position[1];
        auto const z = position[2];
        auto squares = y * y;
        squares = x * x + squares;
        squares = z * z + squares;
        auto const distance = std::sqrt(squares);
        float direction_x = 0.0f;
        float direction_z = 0.0f;
        float measured = 0.0f;
        if (!(distance < EPSILON)) {
            auto const inverse = 1.0f / distance;
            direction_x = x * inverse;
            direction_z = z * inverse;
            measured = distance;
        }
        auto const reference = reference_distance;
        auto const rolloff = rolloff_factor;
        auto effective = measured < reference ? reference : measured;
        auto const farthest = maximum_distance;
        effective = farthest < effective ? farthest : effective;
        auto const excess = effective - reference;
        auto const denominator = rolloff * excess + reference;
        auto attenuated = gain;
        if (denominator >= EPSILON) {
            attenuated = (reference / denominator) * attenuated;
        }
        auto bounded = std::fmin(attenuated, 1.0f);
        bounded = attenuated > 0.0f ? bounded : 0.0f;
        auto const volume = bounded * owner->master_volume;
        auto const limited_volume = std::fmin(volume, 1.0f);
        scale = volume > 0.0f ? limited_volume : 0.0f;
        if (effective >= EPSILON) {
            auto const angle = std::atan2(-direction_x, -direction_z);
            auto const angle_double = static_cast<double>(angle);
            auto const mirrored_fraction = [](float value) {
                auto const sine = std::sin(value);
                auto const complement = 1.0f - sine;
                auto const limited = std::fmin(complement, 1.0f);
                return complement > 0.0f ? limited : 0.0f;
            };
            if (angle > 0.0f && angle_double < engine::radians(180.0)) {
                auto const mirrored = static_cast<float>(engine::radians(180.0) - angle_double);
                auto const chosen = angle > engine::radians(90.0f) ? mirrored : angle;
                right_gain = mirrored_fraction(chosen);
            } else if (!(angle > 0.0f) && angle < 0.0f && !(angle_double <= engine::radians(-180.0))) {
                auto const shifted = static_cast<float>(angle_double + engine::radians(180.0));
                auto const mirrored = static_cast<float>(engine::radians(180.0) - static_cast<double>(shifted));
                auto const chosen = shifted > engine::radians(90.0f) ? mirrored : shifted;
                left_gain = mirrored_fraction(chosen);
            }
        }
    }
    left_gain = left_gain * scale;
    right_gain = right_gain * scale;
    auto const left_limited = std::fmin(left_gain, 1.0f);
    auto const right_limited = std::fmin(right_gain, 1.0f);
    channel_gains[0] = left_gain > 0.0f ? left_limited : 0.0f;
    channel_gains[1] = right_gain > 0.0f ? right_limited : 0.0f;
}

bool SoundMixerSource::next_sample(SoundMixer* owner, SoundMixerBuffer** current, SoundMixerBuffer** following, std::uint32_t* current_position,
                                   std::uint32_t* following_position, std::uint16_t* fraction) {
    *current = nullptr;
    *following = nullptr;
    auto const invalid = [&] {
        playing = false;
        sample_position = 0;
        sample_fraction = 0;
        owner->sources_changed = true;
        return false;
    };
    std::uint64_t queued_count = 0;
    if (mode == SoundBufferMode::static_buffer) {
        *current = static_cast<SoundMixerBuffer*>(static_buffer.get());
        if (*current == nullptr) {
            return invalid();
        }
    } else if (mode == SoundBufferMode::queued) {
        queued_count = static_cast<std::uint64_t>(queue.size());
        auto index = queue_position;
        if (index < queued_count) {
            auto position_now = sample_position;
            while (true) {
                auto* const candidate = static_cast<SoundMixerBuffer*>(queue[index].get());
                *current = candidate;
                auto const candidate_frames = static_cast<std::uint32_t>(candidate->frames);
                if (position_now < candidate_frames) {
                    break;
                }
                position_now = position_now - candidate_frames;
                ++index;
                queue_position = index;
                sample_position = position_now;
                if (queued_count == index) {
                    break;
                }
            }
        }
        if (*current == nullptr) {
            return invalid();
        }
    } else {
        return invalid();
    }
    auto* const buffer = *current;
    auto const frames_in_buffer = static_cast<std::uint32_t>(buffer->frames);
    auto const start = sample_position;
    if (start >= frames_in_buffer) {
        return invalid();
    }
    if (!playing) {
        return false;
    }
    auto step_value = static_cast<double>(buffer->frequency) * static_cast<double>(doppler_pitch);
    step_value = step_value * 65536.0;
    step_value = step_value / static_cast<double>(mixer_sample_rate);
    auto const limited_step = std::fmin(step_value, 2147483647.0);
    auto const bounded_step = step_value > 0.0 ? limited_step : 0.0;
    auto const step = saturating_unsigned_truncation(bounded_step);
    auto const base_fraction = sample_fraction;
    *current_position = start;
    auto const next_position = start + 1;
    *following_position = next_position;
    *fraction = base_fraction;
    auto const total = step + base_fraction;
    if (looping) {
        *following = buffer;
        if (next_position >= frames_in_buffer) {
            *following_position = next_position % frames_in_buffer;
        }
        auto advanced = sample_position + (total >> 16);
        if (advanced >= frames_in_buffer) {
            advanced = advanced % frames_in_buffer;
        }
        sample_position = advanced;
        sample_fraction = static_cast<std::uint16_t>(total);
        return true;
    }
    if (next_position < frames_in_buffer) {
        *following = buffer;
    } else if (mode == SoundBufferMode::static_buffer) {
        *following = buffer;
        *following_position = *current_position;
        *fraction = 0;
    } else {
        auto index = queue_position;
        bool found = false;
        if (index < queued_count) {
            auto position_after = next_position;
            for (; index != queued_count; ++index) {
                auto* const candidate = static_cast<SoundMixerBuffer*>(queue[index].get());
                auto const candidate_frames = static_cast<std::uint32_t>(candidate->frames);
                if (position_after < candidate_frames) {
                    *following_position = position_after;
                    *following = candidate;
                    found = true;
                    break;
                }
                position_after = position_after - candidate_frames;
            }
        }
        if (!found) {
            *following = buffer;
            *following_position = *current_position;
            *fraction = 0;
        }
    }
    auto remaining_position = sample_position + (total >> 16);
    sample_position = remaining_position;
    sample_fraction = static_cast<std::uint16_t>(total);
    if (remaining_position < frames_in_buffer) {
        return true;
    }
    if (mode == SoundBufferMode::static_buffer) {
        playing = false;
        sample_position = 0;
        sample_fraction = 0;
        owner->sources_changed = true;
        return true;
    }
    auto index = queue_position;
    while (index < queued_count) {
        auto const frames_here = static_cast<std::uint32_t>(static_cast<SoundMixerBuffer*>(queue[index].get())->frames);
        if (remaining_position < frames_here) {
            break;
        }
        remaining_position = remaining_position - frames_here;
        sample_position = remaining_position;
        ++index;
        queue_position = index;
        if (index == queued_count) {
            break;
        }
    }
    if (index != queued_count) {
        return true;
    }
    playing = false;
    sample_position = 0;
    sample_fraction = 0;
    owner->sources_changed = true;
    return true;
}
}
