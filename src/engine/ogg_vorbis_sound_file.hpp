#pragma once

#include "engine/base_sound_file.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/sound_file.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

struct OggVorbis_File;

namespace engine {

struct OggVorbisSoundFile : BaseSoundFile {
    explicit OggVorbisSoundFile(File* source);
    ~OggVorbisSoundFile() override;
    IntrusivePointer<SoundFile> clone() const override;
    bool open() override;
    std::uint64_t read(std::uint64_t count, void* buffer) override;
    bool seek_to_start() override;
    void close() override;
    FilePath const& path() const override;

    IntrusivePointer<File> file;
    std::uint64_t played_samples = 0;
    std::unique_ptr<OggVorbis_File> vorbis_file;
    bool vorbis_file_open = false;
    void reset_stream_state();
};

IntrusivePointer<SoundFile> create_ogg_vorbis_sound_file(File* file);

}
