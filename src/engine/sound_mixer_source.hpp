#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"
#include "engine/ref_object.hpp"
#include "engine/sound_mixer.hpp"
#include "engine/sound_mixer_filter.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct SoundMixer;
struct SoundMixerBuffer;

struct SoundMixerSource {
    struct FlagRead {
        bool locked;
        bool value;
    };

    std::weak_ptr<SoundMixer> mixer;
    std::vector<IntrusivePointer<RefObject>> queue;
    IntrusivePointer<RefObject> static_buffer;
    std::uint64_t queue_position;
    std::uint32_t sample_position;
    std::uint16_t sample_fraction;
    SoundMixerFilter left_filter;
    SoundMixerFilter right_filter;
    float mixer_sample_rate;
    float pitch;
    float doppler_pitch;
    float reference_distance;
    float rolloff_factor;
    float maximum_distance;
    std::array<float, 2> channel_gains;
    float gain;
    float environment_send;
    std::int32_t priority;
    std::array<float, 3> velocity;
    std::array<float, 3> position;
    bool playing;
    bool paused;
    bool looping;
    SoundBufferMode mode;
    bool stereo;

    SoundMixerSource(std::weak_ptr<SoundMixer> const& owner, float rate);
    ~SoundMixerSource();
    bool is_playing();
    void play();
    void stop();
    void pause();
    void update_pan(SoundMixer const* owner);
    void update_doppler();
    void set_static_buffer(RefObject* buffer, bool stereo_buffer);
    bool queue_buffer(RefObject* buffer, bool stereo_buffer);
    IntrusivePointer<RefObject> unqueue_buffer();
    void set_pitch(float new_pitch);
    void set_reference_distance(float distance);
    void set_maximum_distance(float distance);
    float get_maximum_distance();
    void set_rolloff_factor(float factor);
    void set_velocity(std::array<float, 3> const* new_velocity);
    void set_position(std::array<float, 3> const* new_position);
    void set_sample_offset(std::int32_t offset);
    std::int32_t get_sample_offset();
    std::uint32_t get_processed_count();
    std::uint64_t get_queued_count();
    void set_gain(float new_gain);
    void set_looping(bool new_looping);
    bool next_sample(SoundMixer* owner, SoundMixerBuffer** current, SoundMixerBuffer** following, std::uint32_t* current_position,
                     std::uint32_t* following_position, std::uint16_t* fraction);
    FlagRead read_flag(bool SoundMixerSource::*member) const;
};
}
