#include "engine/allege.hpp"
#include "engine/csv_helper.hpp"
#include "engine/error_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/mono_to_stereo_adapter_sound_file.hpp"
#include "engine/openal_functions.hpp"
#include "engine/openal/openal.hpp"
#include "engine/sound_file.hpp"
#include "engine/sound_layer_impl.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/static_sound_buffer_impl.hpp"
#include "engine/stereo_to_mono_adapter_sound_file.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cinttypes>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <utility>

namespace engine {
namespace {
constexpr std::int32_t STREAM_BUFFER_COUNT = 2;
constexpr std::uint8_t default_priority = 2;
constexpr std::uint64_t LARGEST_SAMPLE_COUNT = 0x7ffffffe;
constexpr std::uint32_t supported_bits_low = 8;
constexpr std::uint32_t supported_bits_high = 16;

struct MutexHold {
    Mutex& mutex;
    bool held = false;

    explicit MutexHold(Mutex& target) : mutex(target) {}

    MutexHold(MutexHold const&) = delete;
    MutexHold& operator=(MutexHold const&) = delete;

    ~MutexHold() {
        unlock();
    }

    void lock() {
        mutex.lock();
        held = true;
    }

    void unlock() {
        if (held) {
            held = false;
            mutex.unlock();
        }
    }
};

void log_unreadable(FilePath const& path, char const* format, bool path_by_text_function) {
    if (path_by_text_function) {
        std::string text;
        path.get_text(text);
        log_warning(format, text.c_str());
        return;
    }
    auto const text = path.text;
    log_warning(format, text.c_str());
}
}

bool SoundFile::load_to_memory(JobState& job, DecodedSound& decoded, bool debug) {
    decoded.data.reset();
    decoded.bits = 0;
    decoded.stereo = 0;
    decoded.sample_count = 0;
    decoded.frequency = 0;
    if (debug) {
        log_notice("openFile\n");
    }
    if (!open()) {
        auto const error = create_invalid_format_error(path(), "Cannot read sound file", 1);
        job.add_load_error(error);
        return false;
    }
    auto const sample_format = format();
    auto const sample_total = total_samples();
    if (debug) {
        log_notice("%d %d %d %" PRIu64 "\n", sample_format.bits, sample_format.channels, sample_format.frequency, sample_total);
    }
    auto const bits_supported = sample_format.bits == supported_bits_high || sample_format.bits == supported_bits_low;
    auto const channels_supported = sample_format.channels == 1 || sample_format.channels == 2;
    if (!bits_supported || !channels_supported || sample_format.frequency == 0) {
        log_unreadable(path(), "%s: Unsupported sample format\n", true);
        close();
        return false;
    }
    auto const bytes = std::uint64_t{sample_format.channels} * (sample_format.bits / 8) * sample_total;
    if (debug) {
        log_notice("%" PRIu64 "\n", bytes);
    }
    if (bytes >= UINT32_MAX) {
        log_unreadable(path(), "%s: File too large\n", true);
        close();
        return false;
    }
    if (bytes != 0) {
        decoded.data = std::make_unique_for_overwrite<std::uint8_t[]>(bytes);
        if (debug) {
            log_notice("seekBegin\n");
        }
        if (!seek_to_start()) {
            log_unreadable(path(), "%s: Cannot seek to start\n", false);
            close();
            return false;
        }
        if (debug) {
            log_notice("readPCM: %" PRIu64 "\n", sample_total);
        }
        if (read(sample_total, decoded.data.get()) != sample_total) {
            log_unreadable(path(), "%s: Cannot read samples\n", false);
            close();
            return false;
        }
        if (debug) {
            log_notice("..readPCM\n");
        }
    }
    decoded.stereo = sample_format.channels == 2;
    decoded.sample_count = static_cast<std::uint32_t>(sample_total);
    decoded.frequency = sample_format.frequency;
    decoded.bits = sample_format.bits;
    close();
    return true;
}

StaticSoundBufferImpl::~StaticSoundBufferImpl() {
    auto* const owner = layer;
    {
        MutexHold hold{owner->mutex};
        hold.lock();
        auto const found = std::find(owner->static_buffers.begin(), owner->static_buffers.end(), this);
        if (found != owner->static_buffers.end()) {
            owner->static_buffers.erase(found);
        }
        if (name != 0) {
            OpenAlFunctions::instance().delete_al_buffer(name, static_data);
            name = 0;
        }
        data.reset();
    }
    std::atomic_ref{static_sound_memory_bytes}.fetch_sub(static_cast<std::uint64_t>(static_cast<std::int64_t>(size)));
}

void SoundLayerImpl::detach_handle(SoundPlayHandleImpl* handle) {
    MutexHold hold{mutex};
    hold.lock();
    stop_handle(handle);
    handle->buffer.reset();
    auto* const audio_stream = handle->stream.get();
    if (audio_stream == nullptr) {
        return;
    }
    auto const found = std::find(registered_handles.begin(), registered_handles.end(), handle);
    if (found != registered_handles.end()) {
        if (handle->stream_buffers[0] != 0) {
            OpenAlFunctions::instance().delete_al_buffer(handle->stream_buffers[0], false);
            handle->stream_buffers[0] = 0;
        }
        if (handle->stream_buffers[1] != 0) {
            OpenAlFunctions::instance().delete_al_buffer(handle->stream_buffers[1], false);
            handle->stream_buffers[1] = 0;
        }
        handle->next_stream_buffer = 0;
        registered_handles.erase(found);
    }
    handle->stream->close();
    handle->stream.reset();
}

IntrusivePointer<StaticSoundBufferImpl> SoundLayerImpl::create_static_buffer(JobState& job, std::uint8_t const* copied_data, std::unique_ptr<std::uint8_t[]>& adopted_data,
                                                                        std::uint32_t bits, std::uint64_t sample_count, std::uint32_t stereo,
                                                                        std::uint32_t frequency) {
    IntrusivePointer<StaticSoundBufferImpl> result;
    if (enabled) {
        auto const error = OpenAlFunctions::instance().al_get_error();
        if (error != openal::AL_NO_ERROR) {
            log_warning("SoundLayer: error while creating buffers: %s\n", engine::openal::al_error_text(error));
            return result;
        }
    }
    auto const is_mono = (stereo ^ 1) & 1;
    openal::ALenum format = 0;
    if (bits == supported_bits_low && is_mono != 0) {
        format = openal::AL_FORMAT_MONO8;
    } else if (bits == supported_bits_high && is_mono != 0) {
        format = openal::AL_FORMAT_MONO16;
    } else if (bits == supported_bits_low && (stereo & 1) != 0) {
        format = openal::AL_FORMAT_STEREO8;
    } else if (bits == supported_bits_high && (stereo & 1) != 0) {
        format = openal::AL_FORMAT_STEREO16;
    }
    auto const channel_factor = stereo != 0 ? 2u : 1u;
    auto const bytes = std::uint64_t{bits / 8u} * sample_count * channel_factor;
    if (sample_count > LARGEST_SAMPLE_COUNT || bytes >= INT32_MAX) {
        job.add_error("Static sound file too large");
        return result;
    }
    std::unique_ptr<std::uint8_t[]> data;
    if (copied_data != nullptr) {
        data = std::make_unique_for_overwrite<std::uint8_t[]>(bytes);
        std::memcpy(data.get(), copied_data, bytes);
    } else {
        data = std::move(adopted_data);
    }
    result = IntrusivePointer<StaticSoundBufferImpl>{
        new StaticSoundBufferImpl(this, std::move(data), format, static_cast<std::int32_t>(bytes), stereo, static_cast<std::uint32_t>(sample_count), frequency)};
    return result;
}

IntrusivePointer<SoundPlayHandle> SoundLayerImpl::get_static_sound_from_file(JobState& job, FilePath const& path, SoundLoadOption options) {
    IntrusivePointer<SoundPlayHandle> result;
    auto const debug = has_flag(options, SoundLoadOption::debug);
    options &= ~SoundLoadOption::debug;
    if (debug) {
        log_notice("getStaticSoundFromFile: %s\n", path.text.c_str());
    }
    MutexHold hold{mutex};
    std::uint32_t retry_delay = 1;
    bool waited = false;
    StaticSoundBufferImpl* existing = nullptr;
    while (true) {
        hold.lock();
        existing = find_loaded_buffer(path, options);
        if (existing != nullptr) {
            break;
        }
        if (waited || is_loading(path, options)) {
            if (debug) {
                log_notice("bLoadInProgress: %d\n", 1);
            }
            hold.unlock();
            System::sleep(retry_delay);
            retry_delay = std::min(retry_delay, 9u) + 1;
            waited = true;
            continue;
        }
        loading_files.emplace_back(StaticSoundLoadKey{.path = path, .options = options});
        if (debug) {
            log_notice("bLoadInProgress: %d\n", 0);
        }
        hold.unlock();
        if (debug) {
            log_notice("before getSoundFile\n");
        }
        break;
    }
    IntrusivePointer<StaticSoundBufferImpl> buffer;
    if (existing != nullptr) {
        buffer = IntrusivePointer<StaticSoundBufferImpl>::retained(existing);
    } else {
        auto sound_file = get_sound_file(job, path, options);
        if (debug) {
            log_notice("after getSoundFile %d\n", sound_file.get() != nullptr ? 1 : 0);
        }
        if (sound_file.get() != nullptr) {
            if (has_flag(options, SoundLoadOption::mono_to_stereo)) {
                sound_file = IntrusivePointer<SoundFile>{new MonoToStereoAdapterSoundFile(sound_file.get())};
            }
            if (has_flag(options, SoundLoadOption::stereo_to_mono)) {
                sound_file = IntrusivePointer<SoundFile>{new StereoToMonoAdapterSoundFile(sound_file.get())};
            }
            DecodedSound decoded;
            if (debug) {
                log_notice("before loadSoundFileToMemory\n");
            }
            auto const loaded = sound_file->load_to_memory(job, decoded, debug);
            if (debug) {
                log_notice("after loadSoundFileToMemory: %d\n", 1);
            }
            if (loaded) {
                hold.lock();
                buffer = create_static_buffer(job, nullptr, decoded.data, decoded.bits, decoded.sample_count, decoded.stereo, decoded.frequency);
                decoded = {};
                if (buffer.get() != nullptr) {
                    buffer->path.assign(path);
                    buffer->load_options = options;
                    static_buffers.push_back(buffer.get());
                }
            } else {
                decoded.data.reset();
                hold.lock();
            }
        } else {
            hold.lock();
        }
        erase_loading_key(path, options);
        sound_file.reset();
    }
    if (buffer.get() == nullptr) {
        return result;
    }
    result = IntrusivePointer<SoundPlayHandle>{new SoundPlayHandleImpl(this, buffer.get(), nullptr, nullptr, default_priority)};
    hold.unlock();
    buffer.reset();
    return result;
}

IntrusivePointer<SoundPlayHandle> SoundLayerImpl::create_static_sound_from_memory(JobState& job, std::uint8_t const* data, std::uint64_t sample_count,
                                                                             std::uint32_t stereo, std::uint32_t frequency, SoundLoadOption options) {
    IntrusivePointer<SoundPlayHandle> result;
    if (sample_count == 0) {
        return result;
    }
    MutexHold hold{mutex};
    hold.lock();
    std::unique_ptr<std::uint8_t[]> adopted;
    auto buffer = create_static_buffer(job, data, adopted, supported_bits_high, sample_count, stereo, frequency);
    if (buffer.get() == nullptr) {
        hold.unlock();
        return result;
    }
    {
        FilePath empty_path;
        buffer->path.assign(empty_path);
    }
    buffer->load_options = options;
    static_buffers.push_back(buffer.get());
    result =IntrusivePointer<SoundPlayHandle>{new SoundPlayHandleImpl(this, buffer.get(), nullptr, nullptr, default_priority)};
    hold.unlock();
    buffer.reset();
    return result;
}

IntrusivePointer<SoundPlayHandle> SoundLayerImpl::create_stream_handle(AVStream* source) {
    IntrusivePointer<SoundPlayHandle> result;
    if (source == nullptr) {
        return result;
    }
    MutexHold hold{mutex};
    hold.lock();
    std::string stream_name;
    source->name(stream_name);
    if (!source->open()) {
        log_warning("SoundLayer: cannot open stream '%s'\n", stream_name.c_str());
        return result;
    }
    auto const close_stream = [source] { source->close(); };
    std::array<openal::ALuint, STREAM_BUFFER_COUNT> buffers = {};
    if (source->has_audio()) {
        auto const format = source->audio_format();
        if (format.bits != supported_bits_low && format.bits != supported_bits_high) {
            log_warning("SoundLayer: Unsupported sample format with %d Bits (supported: 8 or 16) in stream '%s'\n", format.bits,
                        stream_name.c_str());
            close_stream();
            return result;
        }
        if (format.channels != 1 && format.channels != 2) {
            log_warning("SoundLayer: Unsupported sample format with %d channels (supported: 1 or 2) in stream '%s'\n", format.channels,
                        stream_name.c_str());
            close_stream();
            return result;
        }
        if (format.frequency == 0) {
            log_warning("SoundLayer: Unsupported sample format with 0 Hz (frequency must be > 0) in stream '%s'\n", stream_name.c_str());
            close_stream();
            return result;
        }
        if (enabled) {
            OpenAlFunctions::instance().al_gen_buffers(STREAM_BUFFER_COUNT, buffers.data());
            if (auto const error = OpenAlFunctions::instance().al_get_error(); error != openal::AL_NO_ERROR) {
                log_warning("SoundLayer: cannot create buffers (%s) for stream '%s'\n", engine::openal::al_error_text(error), stream_name.c_str());
                close_stream();
                return result;
            }
        }
    }
    auto* const handle = new SoundPlayHandleImpl(this, nullptr, source, enabled ? buffers.data() : nullptr, default_priority);
    result = IntrusivePointer<SoundPlayHandle>{handle};
    registered_handles.push_back(handle);
    return result;
}
}
