#include "engine/openal/internal_functions.hpp"

#include "engine/allege.hpp"
#include "engine/internal_openal_device.hpp"
#include "engine/internal_openal_implementation.hpp"
#include "engine/log_function.hpp"
#include "engine/openal_library.hpp"
#include "engine/settings_support.hpp"
#include "engine/sound_mixer.hpp"
#include "engine/sound_mixer_buffer.hpp"
#include "engine/sound_mixer_source.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace engine::openal {

namespace {

constexpr std::size_t SOURCE_COUNT = 0x100;
constexpr std::size_t MAXIMUM_COLLECTED_SOURCES = 10;
constexpr ALenum LOOPBACK_FREQUENCY = 0xac44;
constexpr ALenum AL_FREQUENCY = 0x2001;
constexpr ALenum AL_BITS = 0x2002;
constexpr ALenum AL_CHANNELS = 0x2003;
constexpr ALenum AL_SIZE = 0x2004;
constexpr ALenum AL_STOPPED = 0x1014;

void raise_al_error(ALenum code) {
    auto& error = intern_al_error_code;
    if (error == 0) {
        error = code;
    }
}

InternalOpenAlImplementation* open_implementation() {
    auto* const device = internal_openal_device.get();
    if (device == nullptr) {
        return nullptr;
    }
    auto* const implementation = device->implementation.get();
    if (implementation == nullptr) {
        return nullptr;
    }
    return device->opened ? implementation : nullptr;
}

bool is_internal_device(Device* device) {
    if (device == nullptr) {
        return false;
    }
    auto* const internal = internal_openal_device.get();
    if (internal == nullptr) {
        return false;
    }
    return internal->implementation.get() == reinterpret_cast<InternalOpenAlImplementation*>(device);
}

Device* open_named_device(char const* name, bool loopback, char const* message) {
    if (name == nullptr || std::strcmp(name, "intern") == 0) {
        if (auto* const internal = internal_openal_device.get()) {
            return reinterpret_cast<Device*>(internal->open(loopback));
        }
    }
    log_warning(message, name);
    return nullptr;
}

bool contains_extension(char const* extensions, char const* name) {
    std::vector<std::string> parts;
    split_escaped(' ', 0, extensions, parts);
    if (name == nullptr) {
        return false;
    }
    auto const length = std::strlen(name);
    for (auto const& part : parts) {
        if (part.size() == length && std::memcmp(part.data(), name, length) == 0) {
            return true;
        }
    }
    return false;
}

struct CollectedSources {
    std::array<SoundMixerSource*, MAXIMUM_COLLECTED_SOURCES> sources;
    std::int32_t count;
    bool complete;
};

CollectedSources collect_sources(InternalOpenAlImplementation* implementation, ALsizei count, ALuint const* names) {
    CollectedSources result;
    auto const limited = count < static_cast<ALsizei>(MAXIMUM_COLLECTED_SOURCES) ? count : static_cast<ALsizei>(MAXIMUM_COLLECTED_SOURCES);
    result.count = limited > 0 ? limited : 0;
    result.complete = true;
    for (std::int32_t index = 0; index < result.count; ++index) {
        auto* const source = implementation->named_source(names[index]);
        if (source == nullptr) {
            raise_al_error(AL_INVALID_NAME);
            result.complete = false;
            return result;
        }
        result.sources[static_cast<std::size_t>(index)] = source;
    }
    return result;
}

}

ALCboolean intern_alc_close_device(Device* device) {
    auto* const internal = internal_openal_device.get();
    if (!is_internal_device(device)) {
        log_leveled(LogLevel::warning, "%s\n", "ERROR: unknown device in internAlcCloseDevice");
        return 0;
    }
    internal->implementation.reset();
    internal_openal_device->opened = false;
    return 1;
}

Context* intern_alc_create_context(Device* device, ALint const* attributes) {
    if (!is_internal_device(device)) {
        log_leveled(LogLevel::warning, "%s\n", "ERROR: unknown device in internAlcCreateContext");
        return nullptr;
    }
    auto* const implementation = reinterpret_cast<InternalOpenAlImplementation*>(device);
    if (implementation->current_context != nullptr) {
        log_leveled(LogLevel::warning, "%s\n", "Not implemented yet: multiple contexts for internAlcCreateContext");
        return nullptr;
    }
    auto const finish = [&] {
        implementation->current_context = implementation;
        return reinterpret_cast<Context*>(internal_openal_device->implementation->current_context);
    };
    if (attributes == nullptr) {
        if (!implementation->loopback) {
            return finish();
        }
        log_error("Frequency needs to be specified\n");
        return nullptr;
    }
    ALint frequency_value = -1;
    ALint channels_value = -1;
    ALint type_value = 0;
    bool frequency_set = false;
    bool channels_set = false;
    bool type_set = false;
    for (auto const* pair = attributes; *pair != 0; pair += 2) {
        if (pair[0] == ALC_FREQUENCY) {
            frequency_set = true;
            frequency_value = pair[1];
        } else if (pair[0] == ALC_FORMAT_CHANNELS_SOFT) {
            channels_set = true;
            channels_value = pair[1];
        } else if (pair[0] == ALC_FORMAT_TYPE_SOFT) {
            type_set = true;
            type_value = pair[1];
        }
    }
    if (!implementation->loopback) {
        return finish();
    }
if (!frequency_set) {
        log_error("Frequency needs to be specified\n");
        return nullptr;
    }
    if (frequency_value <= 0) {
        log_error("Invalid frequency\n");
        return nullptr;
    }
    if (frequency_value != LOOPBACK_FREQUENCY) {
        log_error("Unsupported frequency\n");
        return nullptr;
    }
    if (!channels_set) {
        log_error("Channel format needs to be specified\n");
        return nullptr;
    }
    if (channels_value != ALC_STEREO_SOFT) {
        log_error("Unsupported channel format\n");
        return nullptr;
    }
    if (!type_set) {
        log_error("Format type needs to be specified\n");
        return nullptr;
    }
    if (type_value != ALC_SHORT_SOFT) {
        log_error("Unsupported format type\n");
        return nullptr;
    }
    return finish();
}

void intern_alc_destroy_context(Context* context) {
    auto* const internal = internal_openal_device.get();
    if (context != nullptr && internal != nullptr && internal->implementation != nullptr &&
        internal->implementation->current_context == reinterpret_cast<InternalOpenAlImplementation*>(context)) {
        internal->implementation->current_context = nullptr;
        internal->opened = false;
        return;
    }
    log_leveled(LogLevel::warning, "%s\n", "Error: unknown context for internAlcDestroyContext");
}

void* intern_alc_get_proc_address(Device*, char const* name) {
    if (std::strcmp("alcLoopbackOpenDeviceSOFT", name) == 0) {
        return reinterpret_cast<void*>(&intern_alc_loopback_open_device);
    }
    if (std::strcmp("alcIsRenderFormatSupportedSOFT", name) == 0) {
        return reinterpret_cast<void*>(&intern_alc_is_render_format_supported);
    }
    if (std::strcmp("alcRenderSamplesSOFT", name) == 0) {
        return reinterpret_cast<void*>(&intern_alc_render_samples);
    }
    log_warning("Not implemented yet: internAlcGetProcAddress: %s\n", name);
    return nullptr;
}

ALCboolean intern_alc_make_context_current(Context* context) {
    auto* const internal = internal_openal_device.get();
    if (context != nullptr && internal != nullptr) {
        auto* const implementation = internal->implementation.get();
        if (implementation != nullptr && implementation->current_context == reinterpret_cast<InternalOpenAlImplementation*>(context)) {
            internal->opened = true;
            return 1;
        }
    } else if (context == nullptr && internal != nullptr) {
        if (internal->implementation != nullptr) {
            internal->opened = false;
            return 1;
        }
    }
    log_warning("ERROR: unknown context in internAlcMakeContextCurrent\n");
    return 0;
}

Device* intern_alc_open_device(char const* name) {
    return open_named_device(name, false, "Not implemented yet: internAlcOpenDevice(%s)\n");
}

Device* intern_alc_loopback_open_device(char const* name) {
    return open_named_device(name, true, "Not implemented yet: internAlcLoopbackOpenDeviceSOFT(%s)\n");
}

ALCboolean intern_alc_is_render_format_supported(Device* device, ALsizei frequency, ALenum channels, ALenum type) {
    if (!is_internal_device(device)) {
        return 0;
    }
    if (!reinterpret_cast<InternalOpenAlImplementation*>(device)->loopback) {
        return 0;
    }
    return frequency == LOOPBACK_FREQUENCY && channels == ALC_STEREO_SOFT && type == ALC_SHORT_SOFT ? 1 : 0;
}

void intern_alc_render_samples(Device* device, void* buffer, ALsizei frames) {
    auto* const internal = internal_openal_device.get();
    if (internal == nullptr || internal->implementation == nullptr || !internal->opened) {
        raise_al_error(AL_INVALID_OPERATION);
        return;
    }
    if (internal->implementation.get() != reinterpret_cast<InternalOpenAlImplementation*>(device)) {
        return;
    }
    internal->implementation->mixer->render_samples(2, frames, static_cast<std::int16_t*>(buffer));
}

ALCboolean intern_alc_is_extension_present(Device*, char const* name) {
    return contains_extension("ALC_ENUMERATION_EXT ALC_SOFT_loopback", name) ? 1 : 0;
}

void intern_al_buffer_data(ALuint buffer, ALenum format, void const* data, ALsizei size, ALsizei frequency) {
    auto* const implementation = open_implementation();
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
        return;
    }
    bool format_valid = true;
    std::int32_t channels = 0;
    std::int32_t bits = 0;
    switch (format) {
        case AL_FORMAT_MONO8:
            channels = 1;
            bits = 8;
            break;
        case AL_FORMAT_MONO16:
            channels = 1;
            bits = 16;
            break;
        case AL_FORMAT_STEREO8:
            channels = 2;
            bits = 8;
            break;
        case AL_FORMAT_STEREO16:
            channels = 2;
            bits = 16;
            break;
        default:
            format_valid = false;
            raise_al_error(AL_INVALID_ENUM);
            break;
    }
    auto* const target = implementation->named_buffer(buffer);
    if (target == nullptr) {
        raise_al_error(AL_INVALID_NAME);
        return;
    }
    if (target->queued) {
        raise_al_error(AL_INVALID_OPERATION);
        return;
    }
    if (!format_valid) {
        return;
    }
    auto const frames = size / channels / (bits / 8);
    target->set_data(data, channels, bits, frequency, frames);
}

void intern_al_delete_buffers(ALsizei count, ALuint const* names) {
    for (ALsizei index = 0; index < count; ++index) {
        auto* const implementation = open_implementation();
        if (implementation == nullptr) {
            raise_al_error(AL_INVALID_OPERATION);
            continue;
        }
        if (implementation->named_buffer(names[index]) == nullptr) {
            raise_al_error(AL_INVALID_NAME);
            continue;
        }
        implementation->buffers[names[index] - 1].reset();
    }
}

void intern_al_delete_sources(ALsizei count, ALuint const* names) {
    for (ALsizei index = 0; index < count; ++index) {
        auto* const implementation = open_implementation();
        if (implementation == nullptr) {
            raise_al_error(AL_INVALID_OPERATION);
            continue;
        }
        auto const slot = names[index] - 1;
        if (slot > SOURCE_COUNT - 1 || implementation->sources[slot] == nullptr) {
            raise_al_error(AL_INVALID_NAME);
            continue;
        }
        implementation->sources[slot].reset();
    }
}

void intern_al_gen_buffers(ALsizei count, ALuint* names) {
    for (ALsizei index = 0; index < count; ++index) {
        names[index] = intern_create_buffer();
    }
}

void intern_al_gen_sources(ALsizei count, ALuint* names) {
    for (ALsizei index = 0; index < count; ++index) {
        names[index] = intern_create_source();
    }
}

void intern_al_get_bufferi(ALuint buffer, ALenum parameter, ALint* value) {
    auto* const implementation = open_implementation();
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
        return;
    }
    if (buffer == 0) {
        return;
    }
    auto* const target = implementation->named_buffer(buffer);
    if (target == nullptr) {
        raise_al_error(AL_INVALID_NAME);
        return;
    }
    switch (parameter) {
        case AL_FREQUENCY:
            *value = target->get_frequency();
            return;
        case AL_BITS:
            *value = target->get_bits();
            return;
        case AL_CHANNELS:
            *value = target->get_channels();
            return;
        case AL_SIZE:
            *value = target->get_size();
            return;
        default:
            log_warning("Not implemented yet: internAlGetBufferi(%d, 0x%x)\n", static_cast<std::int32_t>(buffer), static_cast<std::uint32_t>(parameter));
            return;
    }
}

void intern_al_get_sourcef(ALuint source, ALenum parameter, ALfloat* value) {
    auto* const implementation = open_implementation();
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
        return;
    }
    if (source == 0) {
        return;
    }
    auto* const target = implementation->named_source(source);
    if (target == nullptr) {
        raise_al_error(AL_INVALID_NAME);
        return;
    }
    if (parameter != AL_MAX_DISTANCE) {
        log_warning("Not implemented yet: internAlGetSourcef(%d, 0x%x)\n", static_cast<std::int32_t>(source), static_cast<std::uint32_t>(parameter));
        return;
    }
    *value = target->get_maximum_distance();
}

void intern_al_get_sourcei(ALuint source, ALenum parameter, ALint* value) {
    auto* const implementation = open_implementation();
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
        return;
    }
    if (source == 0) {
        return;
    }
    auto* const target = implementation->named_source(source);
    if (target == nullptr) {
        raise_al_error(AL_INVALID_NAME);
        return;
    }
    switch (parameter) {
        case AL_SOURCE_STATE:
            *value = target->is_playing() ? AL_PLAYING : AL_STOPPED;
            return;
        case AL_BUFFERS_QUEUED:
            *value = static_cast<ALint>(target->get_queued_count());
            return;
        case AL_BUFFERS_PROCESSED:
            *value = static_cast<ALint>(target->get_processed_count());
            return;
        case AL_SAMPLE_OFFSET:
            *value = target->get_sample_offset();
            return;
        default:
            log_warning("Not implemented yet: internAlGetSourcei(%d, 0x%x)\n", static_cast<std::int32_t>(source), static_cast<std::uint32_t>(parameter));
            return;
    }
}

ALCboolean intern_al_is_extension_present(char const* name) {
    return contains_extension("", name) ? 1 : 0;
}

void intern_al_source3f(ALuint source, ALenum parameter, ALfloat first, ALfloat second, ALfloat third) {
    auto* const implementation = open_implementation();
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
        return;
    }
    auto* const target = implementation->named_source(source);
    if (target == nullptr) {
        raise_al_error(AL_INVALID_NAME);
        return;
    }
    std::array<float, 3> const values = {first, second, third};
    if (parameter == AL_POSITION) {
        target->set_position(&values);
        return;
    }
    if (parameter == AL_VELOCITY) {
        target->set_velocity(&values);
        return;
    }
    log_warning("Not implemented yet: internAlSource3f(%d, 0x%x)\n", static_cast<std::int32_t>(source), static_cast<std::uint32_t>(parameter));
}

void intern_al_sourcef(ALuint source, ALenum parameter, ALfloat value) {
    auto* const implementation = open_implementation();
    SoundMixerSource* target = nullptr;
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
    } else {
        target = implementation->named_source(source);
        if (target == nullptr) {
            raise_al_error(AL_INVALID_NAME);
        }
    }
    if (target != nullptr) {
        switch (parameter) {
            case AL_PITCH:
                target->set_pitch(value);
                return;
            case AL_GAIN:
                target->set_gain(value);
                return;
            case AL_REFERENCE_DISTANCE:
                target->set_reference_distance(value);
                return;
            case AL_ROLLOFF_FACTOR:
                target->set_rolloff_factor(value);
                return;
            case AL_MAX_DISTANCE:
                target->set_maximum_distance(value);
                return;
            default:
                break;
        }
    }
    log_warning("Not implemented yet: internAlSourcef(%d, 0x%x, %f)\n", static_cast<std::int32_t>(source), static_cast<std::uint32_t>(parameter),
                static_cast<double>(value));
}

void intern_al_sourcefv(ALuint source, ALenum parameter, ALfloat const* values) {
    auto* const implementation = open_implementation();
    SoundMixerSource* target = nullptr;
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
    } else {
        target = implementation->named_source(source);
        if (target == nullptr) {
            raise_al_error(AL_INVALID_NAME);
        }
    }
    if (target != nullptr) {
        if (parameter == AL_POSITION) {
            std::array<float, 3> const copied = {values[0], values[1], values[2]};
            target->set_position(&copied);
            return;
        }
        if (parameter == AL_VELOCITY) {
            std::array<float, 3> const copied = {values[0], values[1], values[2]};
            target->set_velocity(&copied);
            return;
        }
    }
    log_warning("Not implemented yet: internAlSourcefv(%d, 0x%x)\n", static_cast<std::int32_t>(source), static_cast<std::uint32_t>(parameter));
}

void intern_al_sourcei(ALuint source, ALenum parameter, ALint value) {
    auto* const implementation = open_implementation();
    SoundMixerSource* target = nullptr;
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
    } else {
        target = implementation->named_source(source);
        if (target == nullptr) {
            raise_al_error(AL_INVALID_NAME);
        }
    }
    if (target != nullptr) {
        if (parameter == AL_LOOPING) {
            target->set_looping(value != 0);
            return;
        }
        if (parameter == AL_SAMPLE_OFFSET) {
            target->set_sample_offset(value);
            return;
        }
        if (parameter == AL_BUFFER) {
            if (value == 0) {
                target->set_static_buffer(nullptr, false);
                return;
            }
            auto* const target_buffer = implementation->named_buffer(static_cast<ALuint>(value));
            if (target_buffer == nullptr) {
                raise_al_error(AL_INVALID_NAME);
                return;
            }
            target->set_static_buffer(target_buffer, target_buffer->get_channels() == 2);
            return;
        }
    }
    log_warning("Not implemented yet: internAlSourcei(%d, 0x%x, %d)\n", static_cast<std::int32_t>(source), static_cast<std::uint32_t>(parameter), value);
}

void intern_al_source_play(ALuint source) {
    auto* const implementation = open_implementation();
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
        return;
    }
    auto* const target = implementation->named_source(source);
    if (target == nullptr) {
        raise_al_error(AL_INVALID_NAME);
        return;
    }
    target->play();
}

void intern_al_source_playv(ALsizei count, ALuint const* sources) {
    auto* const implementation = open_implementation();
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
        return;
    }
    auto const collected = collect_sources(implementation, count, sources);
    if (!collected.complete) {
        return;
    }
    if (collected.count >= 1) {
        implementation->mixer->play_sources(collected.count, collected.sources.data());
    }
}

void intern_al_source_pause(ALuint source) {
    auto* const implementation = open_implementation();
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
        return;
    }
    auto* const target = implementation->named_source(source);
    if (target == nullptr) {
        raise_al_error(AL_INVALID_NAME);
        return;
    }
    target->pause();
}

void intern_al_source_queue_buffers(ALuint source, ALsizei count, ALuint const* buffers) {
    for (ALsizei index = 0; index < count; ++index) {
        intern_queue_buffer(source, buffers[index]);
    }
}

void intern_al_source_stop(ALuint source) {
    auto* const implementation = open_implementation();
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
        return;
    }
    auto* const target = implementation->named_source(source);
    if (target == nullptr) {
        raise_al_error(AL_INVALID_NAME);
        return;
    }
    target->stop();
}

void intern_al_source_stopv(ALsizei count, ALuint const* sources) {
    auto* const implementation = open_implementation();
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
        return;
    }
    auto const collected = collect_sources(implementation, count, sources);
    if (!collected.complete) {
        return;
    }
    if (collected.count >= 1) {
        implementation->mixer->stop_sources(collected.count, collected.sources.data());
    }
}

void intern_al_source_unqueue_buffers(ALuint source, ALsizei count, ALuint* buffers) {
    for (ALsizei index = 0; index < count; ++index) {
        buffers[index] = intern_unqueue_buffer(source);
    }
}

ALuint intern_create_source() {
    auto* const implementation = open_implementation();
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
        return 0;
    }
    std::size_t slot = 0;
    while (implementation->sources[slot] != nullptr) {
        ++slot;
        if (slot == SOURCE_COUNT) {
            raise_al_error(AL_OUT_OF_MEMORY);
            return 0;
        }
    }
    std::weak_ptr<SoundMixer> const weak = implementation->mixer;
    implementation->sources[slot] = std::make_unique<SoundMixerSource>(weak, static_cast<float>(implementation->mixer->sample_rate));
    return static_cast<ALuint>(slot + 1);
}

ALuint intern_create_buffer() {
    auto* const implementation = open_implementation();
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
        return 0;
    }
    auto& buffers = implementation->buffers;
    auto const count = static_cast<std::int32_t>(buffers.size());
    std::int32_t slot = count;
    for (std::int32_t index = 0; index < count; ++index) {
        if (buffers[index] == nullptr) {
            slot = index;
            break;
        }
    }
    if (slot == count) {
        buffers.emplace_back();
    }
    std::weak_ptr<SoundMixer> const weak = implementation->mixer;
    buffers[slot].reset(new SoundMixerBuffer(weak));
    return static_cast<ALuint>(slot + 1);
}

void intern_queue_buffer(ALuint source, ALuint buffer) {
    auto* const implementation = open_implementation();
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
        return;
    }
    if (buffer == 0 || source - 1 > SOURCE_COUNT - 1) {
        raise_al_error(AL_INVALID_NAME);
        return;
    }
    auto* const target_buffer = implementation->named_buffer(buffer);
    auto* const target_source = implementation->sources[source - 1].get();
    if (target_buffer == nullptr || target_source == nullptr) {
        raise_al_error(AL_INVALID_NAME);
        return;
    }
    if (!target_source->queue_buffer(target_buffer, true) && intern_al_error_code == 0) {
        intern_al_error_code = AL_INVALID_VALUE;
    }
}

ALuint intern_unqueue_buffer(ALuint source) {
    auto* implementation = open_implementation();
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
        return 0;
    }
    auto* const target = implementation->named_source(source);
    if (target == nullptr) {
        raise_al_error(AL_INVALID_NAME);
        return 0;
    }
    auto const retained = target->unqueue_buffer();
    if (retained == nullptr) {
        raise_al_error(AL_INVALID_VALUE);
        return 0;
    }
    implementation = open_implementation();
    if (implementation == nullptr) {
        raise_al_error(AL_INVALID_OPERATION);
        return 0;
    }
    auto const& buffers = implementation->buffers;
    ASSERT(buffers.size() < UINT32_MAX);
    for (std::size_t position = 0; position != buffers.size(); ++position) {
        if (buffers[position].get() == retained.get()) {
            return static_cast<ALuint>(position) + 1;
        }
    }
    raise_al_error(AL_INVALID_VALUE);
    return 0;
}

}
