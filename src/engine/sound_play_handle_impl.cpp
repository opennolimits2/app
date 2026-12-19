#include "engine/sound_layer_impl.hpp"

#include "engine/allege.hpp"
#include "engine/csv_helper.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/openal_capabilities.hpp"
#include "engine/openal_functions.hpp"
#include "engine/openal/openal.hpp"
#include "engine/scalar_math.hpp"
#include "engine/sound_file.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/static_sound_buffer_impl.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cinttypes>
#include <cstdint>
#include <limits>
#include <string>

namespace engine {
float SoundPlayHandleImpl::distance_attenuated(Vector3<float> const& listener_position, float input_gain) const {
    auto const distance = length(listener_position - position);
    auto const reference = reference_distance;
    auto const at_least_reference = distance < reference ? reference : distance;
    auto const clamped = maximum_distance < at_least_reference ? maximum_distance : at_least_reference;
    auto const denominator = rolloff_factor * (clamped - reference) + reference;
    if (!(denominator >= 0x1p-22f)) {
        return input_gain;
    }
    return unit_clamped(input_gain * (reference / denominator));
}

void SoundPlayHandleImpl::release_source() {
    openal::ALint offset = 0;
    auto* current = source;
    if (current == nullptr) {
        return;
    }
    auto const name = current->name;
    current->handle = nullptr;
    source = nullptr;
    if (!streaming) {
        OpenAlFunctions::instance().al_get_source_i(name, openal::AL_SAMPLE_OFFSET, &offset);
        OpenAlFunctions::instance().check_al_error("alGetSourcei");
        sample_offset = offset;
    }
    OpenAlFunctions::instance().al_source_f(name, openal::AL_GAIN, 0);
    OpenAlFunctions::instance().check_al_error("alSourcef");
    OpenAlFunctions::instance().al_source_stop(name);
    OpenAlFunctions::instance().check_al_error("alSourceStop");
    if (!streaming) {
        OpenAlFunctions::instance().al_source_i(name, openal::AL_BUFFER, 0);
        OpenAlFunctions::instance().check_al_error("alSourcei G");
        return;
    }
    openal::ALint queued = 0;
    OpenAlFunctions::instance().al_get_source_i(name, openal::AL_BUFFERS_QUEUED, &queued);
    OpenAlFunctions::instance().check_al_error("alGetSourcei");
    while (queued-- != 0) {
        openal::ALuint unqueued = 0;
        OpenAlFunctions::instance().al_source_unqueue_buffers(name, 1, &unqueued);
        OpenAlFunctions::instance().check_al_error("alSourceUnqueueBuffers");
    }
}

SoundPlayHandleImpl::~SoundPlayHandleImpl() {
    if (layer != nullptr) {
        layer->detach_handle(this);
    }
}

SoundPlayHandleImpl::SoundPlayHandleImpl(SoundLayerImpl* owner, StaticSoundBufferImpl* static_buffer, AVStream* audio_stream,
                                         openal::ALuint const* existing_stream_buffers, std::uint8_t initial_priority)
    : SoundPlayHandle(audio_stream) {
    frequency = 0;
    sample_count = 0;
    layer = owner;
    buffer = IntrusivePointer<StaticSoundBufferImpl>::retained(static_buffer);
    source = nullptr;
    playback = PlaybackState::stopped;
    pitch = 1.0f;
    priority = initial_priority;
    position = {};
    start_position = {};
    velocity = {};
    gain = 1.0f;
    reference_distance = 1.0f;
    maximum_distance = std::numeric_limits<float>::max();
    rolloff_factor = 1.0f;
    attenuated_gain = 0;
    environment_mix = {};
    sample_offset = 0;
    stereo = false;
    relative = false;
    streaming = false;
    start_position_locked = true;
    stationary = true;
    music = false;
    next_stream_buffer = 0;
    pending_commands.store(0, std::memory_order_release);
    starting = false;
    if (static_buffer != nullptr) {
        stereo = static_buffer->stereo;
        frequency = static_cast<std::int32_t>(static_buffer->frequency);
        sample_count = static_buffer->sample_count;
    }
    stream_buffers = {};
    if (audio_stream != nullptr) {
        ASSERT(audio_stream->is_opened());
        streaming = true;
        sample_count = 0;
        frequency = static_cast<std::int32_t>(audio_stream->audio_format().frequency);
        music = true;
        stereo = true;
        if (existing_stream_buffers != nullptr) {
            stream_buffers[0] = existing_stream_buffers[0];
            stream_buffers[1] = existing_stream_buffers[1];
        }
    }
}
}
