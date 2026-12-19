#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"
#include "engine/ref_object.hpp"
#include "engine/sound_mixer.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct SoundMixer;

struct SoundMixerBuffer : RefObject {
    struct SamplePair {
        std::int16_t left;
        std::int16_t right;
    };

    explicit SoundMixerBuffer(std::weak_ptr<SoundMixer> const& owner);

    std::weak_ptr<SoundMixer> mixer;
    std::vector<std::uint8_t> data;
    std::int32_t bits = 0;
    std::int32_t frequency = 0;
    std::int32_t frames = 0;
    std::uint8_t channels = 0;
    bool queued = false;

    void set_data(void const* source, std::int32_t channel_count, std::int32_t bits_per_sample, std::int32_t sample_frequency,
                  std::int32_t frame_count);
    std::int32_t get_frequency();
    std::int32_t get_bits();
    std::int32_t get_channels();
    std::int32_t get_size();
    SamplePair read_sample_pair(std::uint32_t position) const;
};
}
