#include "engine/ogg_vorbis_sound_file.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vorbis/vorbisfile.h>

#include <algorithm>
#include <new>
#include <utility>

namespace engine {
namespace {
constexpr std::uint32_t SCRATCH_SIZE = 0x1000;
constexpr std::uint8_t BYTES_PER_SAMPLE = 2;

std::size_t read_callback(void* buffer, std::size_t size, std::size_t count, void* source) {
    return static_cast<File*>(source)->read(buffer, size, count);
}

int seek_callback(void* source, ogg_int64_t offset, int whence) {
    return static_cast<File*>(source)->seek(offset, static_cast<SeekOrigin>(whence)) - 1;
}

int close_callback(void* source) {
    return static_cast<File*>(source)->close() - 1;
}

long tell_callback(void* source) {
    return static_cast<long>(static_cast<File*>(source)->tell());
}

}

void OggVorbisSoundFile::reset_stream_state() {
    reset();
    played_samples = 0;
    vorbis_file_open = false;
}

OggVorbisSoundFile::OggVorbisSoundFile(File* source)
    : file(IntrusivePointer<File>::retained(source)), vorbis_file(std::make_unique<OggVorbis_File>()) {}

OggVorbisSoundFile::~OggVorbisSoundFile() = default;

IntrusivePointer<SoundFile> OggVorbisSoundFile::clone() const {
    auto const cloned = file->clone();
    return create_ogg_vorbis_sound_file(cloned.get());
}

IntrusivePointer<SoundFile> create_ogg_vorbis_sound_file(File* file) {
    return IntrusivePointer<SoundFile>{new OggVorbisSoundFile(file)};
}

FilePath const& OggVorbisSoundFile::path() const {
    return file->path();
}

bool OggVorbisSoundFile::open() {
    if (!file->open_for_reading()) {
        return false;
    }
    ov_callbacks const callbacks = {.read_func = &read_callback, .seek_func = &seek_callback, .close_func = &close_callback, .tell_func = &tell_callback};
    if (ov_open_callbacks(file.get(), vorbis_file.get(), nullptr, 0, callbacks) != 0) {
        file->close();
        return false;
    }
    vorbis_file_open = true;
    if (ov_streams(vorbis_file.get()) >= 1) {
        if (auto const* const info = ov_info(vorbis_file.get(), 0)) {
            sample_format.channels = 0;
            sample_format.bits = 16;
            auto const rate = std::min<long>(info->rate, 0x7fffffff);
            sample_format.frequency = static_cast<std::uint32_t>(rate > 0 ? rate : 0);
            if (info->channels == 1 || info->channels == 2) {
                sample_format.channels = static_cast<std::uint8_t>(info->channels);
                sample_count = static_cast<std::uint64_t>(ov_pcm_total(vorbis_file.get(), 0));
                opened = true;
                return true;
            }
        }
    }
    OggVorbisSoundFile::close();
    return false;
}

std::uint64_t OggVorbisSoundFile::read(std::uint64_t count, void* buffer) {
    if (!opened) {
        return 0;
    }
    std::uint64_t const frame_bytes = std::uint64_t{sample_format.channels} * BYTES_PER_SAMPLE;
    std::uint32_t chunk_bytes = SCRATCH_SIZE;
    if (frame_bytes != 2 && frame_bytes != 4) {
        chunk_bytes = SCRATCH_SIZE / static_cast<std::uint32_t>(frame_bytes) * static_cast<std::uint32_t>(frame_bytes);
    }
    std::uint64_t bytes_read = 0;
    if (!error) {
        std::array<char, SCRATCH_SIZE> scratch;
        auto remaining_bytes = frame_bytes * count;
        while (!end_reached && remaining_bytes != 0) {
            auto const requested = std::min<std::uint64_t>(remaining_bytes, chunk_bytes);
            auto* const destination = buffer == nullptr ? scratch.data() : static_cast<char*>(buffer) + bytes_read;
            int bitstream = 0;
            auto const result =
                ov_read(vorbis_file.get(), destination, static_cast<int>(requested), 0, BYTES_PER_SAMPLE, 1, &bitstream);
            if (result < 0) {
                error = true;
                break;
            }
            if (result == 0) {
                end_reached = true;
            }
            bytes_read += static_cast<std::uint64_t>(result);
            remaining_bytes -= static_cast<std::uint64_t>(result);
            if (error) {
                break;
            }
        }
    }
    auto const frames = bytes_read / frame_bytes;
    played_samples += frames;
    return frames;
}

bool OggVorbisSoundFile::seek_to_start() {
    if (!opened) {
        return false;
    }
    if (ov_pcm_seek(vorbis_file.get(), 0) != 0) {
        error = true;
        return false;
    }
    played_samples = 0;
    end_reached = false;
    return true;
}

void OggVorbisSoundFile::close() {
    if (!vorbis_file_open) {
        return;
    }
    if (ov_clear(vorbis_file.get()) == 0) {
        reset_stream_state();
    }
}
}
