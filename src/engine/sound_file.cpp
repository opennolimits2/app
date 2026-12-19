#include "engine/sound_file.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/flac_sound_file.hpp"
#include "engine/intern/shared_const_memory_file.hpp"
#include "engine/job_state.hpp"
#include "engine/mono_to_stereo_adapter_sound_file.hpp"
#include "engine/ogg_vorbis_sound_file.hpp"
#include "engine/scalar_math.hpp"
#include "engine/sound_file_based_on_underlaying_sound_file.hpp"
#include "engine/stereo_to_mono_adapter_sound_file.hpp"
#include "engine/string_tools.hpp"
#include "engine/wav_sound_file.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
namespace {
constexpr std::uint8_t eight_bits = 8;
constexpr std::uint8_t sixteen_bits = 16;
constexpr std::int32_t largest_sixteen_bit_sample = 0x7fff;
constexpr std::int32_t smallest_sixteen_bit_sample = -0x8000;
constexpr std::int32_t LARGEST_EIGHT_BIT_SAMPLE = 0xff;

}

template <typename Adapter>
bool SoundFileBasedOnUnderlayingSoundFile::open_adapter(Adapter* adapter, std::uint8_t converted_channels) {
    auto* const underlying = adapter->underlaying.get();
    if (!underlying->is_opened()) {
        adapter->converting = false;
    }
    auto const opened = underlying->open();
    if (!opened) {
        return opened;
    }
    auto const format = underlying->format();
    if (format.channels == converted_channels && (format.bits == sixteen_bits || format.bits == eight_bits)) {
        adapter->converting = true;
    }
    return opened;
}

template <typename Adapter>
void SoundFileBasedOnUnderlayingSoundFile::close_adapter(Adapter* adapter) {
    adapter->converting = false;
    adapter->underlaying->close();
}

bool MonoToStereoAdapterSoundFile::open() {
    return open_adapter(this, 1);
}

std::uint64_t MonoToStereoAdapterSoundFile::read(std::uint64_t count, void* buffer) {
    auto const read_count = underlaying->read(count, buffer);
    if (read_count == 0 || !converting) {
        return read_count;
    }
    auto const bits = format().bits;
    if (bits == eight_bits) {
        auto* const samples = static_cast<std::uint8_t*>(buffer);
        for (auto remaining = read_count; remaining != 0; --remaining) {
            auto const sample = samples[remaining - 1];
            samples[2 * remaining - 2] = sample;
            samples[2 * remaining - 1] = sample;
        }
        return read_count;
    }
    if (bits == sixteen_bits) {
        auto* const samples = static_cast<std::uint16_t*>(buffer);
        for (auto remaining = read_count; remaining != 0; --remaining) {
            auto const sample = samples[remaining - 1];
            samples[2 * remaining - 2] = sample;
            samples[2 * remaining - 1] = sample;
        }
    }
    return read_count;
}

void MonoToStereoAdapterSoundFile::close() {
    close_adapter(this);
}

bool StereoToMonoAdapterSoundFile::open() {
    return open_adapter(this, 2);
}

std::uint64_t StereoToMonoAdapterSoundFile::read(std::uint64_t count, void* buffer) {
    if (count == 0 || !converting) {
        return underlaying->read(count, buffer);
    }
    auto const bits = format().bits;
    AlignedBuffer interleaved;
    auto const bytes = count * ((static_cast<std::uint64_t>(bits) + 7) / 8) * 2;
    if (bytes != 0) {
        interleaved.data = static_cast<std::uint8_t*>(allocate_aligned_memory(bytes));
    }
    auto const read_count = underlaying->read(count, interleaved.data);
    if (read_count == 0) {
        return read_count;
    }
    if (bits == eight_bits) {
        auto const* const source = interleaved.data;
        auto* const destination = static_cast<std::uint8_t*>(buffer);
        for (std::uint64_t index = 0; index < read_count; ++index) {
            auto const first = static_cast<float>(source[2 * index]);
            auto const second = static_cast<float>(source[2 * index + 1]);
            auto sample = round_to_integer((first + second) * 0.5f);
            sample = sample < LARGEST_EIGHT_BIT_SAMPLE ? sample : LARGEST_EIGHT_BIT_SAMPLE;
            sample = sample > 0 ? sample : 0;
            destination[index] = static_cast<std::uint8_t>(sample);
        }
        return read_count;
    }
    if (bits == sixteen_bits) {
        auto const* const source = reinterpret_cast<std::int16_t const*>(interleaved.data);
        auto* const destination = static_cast<std::int16_t*>(buffer);
        for (std::uint64_t index = 0; index < read_count; ++index) {
            auto const first = static_cast<float>(source[2 * index]);
            auto const second = static_cast<float>(source[2 * index + 1]);
            auto sample = round_to_integer((first + second) * 0.5f);
            sample = sample < largest_sixteen_bit_sample ? sample : largest_sixteen_bit_sample;
            sample = sample > smallest_sixteen_bit_sample ? sample : smallest_sixteen_bit_sample;
            destination[index] = static_cast<std::int16_t>(sample);
        }
    }
    return read_count;
}

void StereoToMonoAdapterSoundFile::close() {
    close_adapter(this);
}

IntrusivePointer<SoundFile> get_sound_file(JobState& job, FilePath const& path, SoundLoadOption options) {
    IntrusivePointer<SoundFile> result;
    auto const reads_into_memory = has_flag(options, SoundLoadOption::in_memory);
    auto file = job.open_file(path, false);
    if (file == nullptr) {
        return result;
    }
    std::string extension;
    path.get_extension(extension);
    to_lower(extension);
    auto const is_flac = extension == ".flac";
    auto const is_ogg = extension == ".ogg";
    auto const is_wav = extension == ".wav";
    if (!is_flac && !is_ogg && !is_wav) {
        job.add_error_formatted("Error: Unsupported sound file extension: %s, only .wav|.ogg|.flac are supported.", extension.c_str());
        return result;
    }
    if (reads_into_memory) {
        auto const blob = read_file_into_blob(file.get());
        file = intern::SharedConstMemoryFile::create(blob.get(), file->path());
    }
    if (is_flac) {
        return IntrusivePointer<SoundFile>{new FlacSoundFile(file.get())};
    }
    if (is_ogg) {
        return create_ogg_vorbis_sound_file(file.get());
    }
    return IntrusivePointer<SoundFile>{new WavSoundFile(file.get())};
}

IntrusivePointer<Tools::SharedConstMemoryBlob> read_file_into_blob(File* file) {
    auto* const blob = new Tools::SharedConstMemoryBlob();
    IntrusivePointer<Tools::SharedConstMemoryBlob> reference(blob);
    if (!file->open_for_reading()) {
        return reference;
    }
    auto const size = file->size();
    blob->size = static_cast<std::uint64_t>(size);
    if (size != 0) {
        blob->own_data.resize(static_cast<std::size_t>(size));
        auto const read = file->read(blob->own_data.data(), 1, blob->size);
        blob->data = blob->own_data.data();
        blob->size = read;
    }
    file->close();
    return reference;
}
}
