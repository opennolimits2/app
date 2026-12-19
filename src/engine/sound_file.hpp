#pragma once

#include "engine/audio_only_av_stream.hpp"
#include "engine/av_stream.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/shared_const_memory_blob.hpp"
#include "engine/sound_load_option.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {

struct DecodedSound;
struct JobState;

struct SoundFormat {
    std::uint32_t frequency = 0;
    std::uint8_t channels = 0;
    std::uint8_t bits = 0;
};

struct SoundFile : RefObject {
    virtual IntrusivePointer<SoundFile> clone() const = 0;
    virtual bool open() = 0;
    virtual std::uint64_t read(std::uint64_t count, void* buffer) = 0;
    virtual bool seek_to_start() = 0;
    virtual void close() = 0;
    virtual FilePath const& path() const = 0;
    virtual bool is_opened() const = 0;
    virtual bool has_error() const = 0;
    virtual std::uint64_t total_samples() const = 0;
    virtual SoundFormat format() const = 0;

    bool load_to_memory(JobState& job, DecodedSound& decoded, bool debug);
};

IntrusivePointer<SoundFile> get_sound_file(JobState& job, FilePath const& path, SoundLoadOption options);
IntrusivePointer<Tools::SharedConstMemoryBlob> read_file_into_blob(File* file);

}
