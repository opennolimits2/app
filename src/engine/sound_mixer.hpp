#pragma once

#include "engine/c_dsp_sound_buffer.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct Reverb;
struct SoundMixer;
struct SoundMixerBuffer;
struct SoundMixerSource;

using SoundMixerRenderFunction = void (*)(SoundMixer* mixer, std::int32_t channels, std::int32_t frames, std::int16_t* output);

struct SoundMixerBackend {
    virtual ~SoundMixerBackend() = default;
    virtual bool query(SoundMixerRenderFunction render, SoundMixer* mixer) = 0;
    virtual bool close() = 0;
    virtual std::uint32_t frequency() = 0;
    virtual void prepare() = 0;
    virtual void pause() = 0;
};

struct SoundMixer {
    struct ReverbSoundBufferAdapter : cDsp::cSoundBuffer<float> {
        ReverbSoundBufferAdapter(float* samples, std::uint32_t frame_count);
        std::uint32_t get_frame_count() const override;
        std::uint32_t get_channel_count() const override;
        float* get_first_channel() const override;
        float* get_second_channel() const override;

        float* samples;
        std::uint32_t frame_count;
    };

    SoundMixer(bool loopback_mixer, std::int32_t mixer_frequency);
    ~SoundMixer();

    std::vector<SoundMixerSource*> sources;
    std::unique_ptr<SoundMixerBackend> backend;
    std::unique_ptr<Reverb> reverb;
    Mutex mutex;
    double sample_rate;
    std::int32_t frequency;
    float master_volume;
    bool started;
    bool loopback;
    bool environment_enabled;
    bool sources_changed;

    bool initialize();
    bool stop_backend();
    void render(std::int32_t channels, std::int32_t frames, std::int16_t* output);
    void render_samples(std::int32_t channels, std::int32_t frames, std::int16_t* output);
    void play_sources(std::int32_t count, SoundMixerSource* const* selected);
    void stop_sources(std::int32_t count, SoundMixerSource* const* selected);

    static std::shared_ptr<SoundMixer> acquire(bool loopback_mixer, std::int32_t frequency);

private:
    static bool source_precedes(SoundMixerSource* first, SoundMixerSource* second);
    static float normalize_sample(float value);
    static std::int16_t quantize(float value);
    static void render_for_backend(SoundMixer* mixer, std::int32_t channels, std::int32_t frames, std::int16_t* output);
};

enum class SoundBufferMode : std::uint8_t {
    none = 0,
    static_buffer = 1,
    queued = 2,
};

}
