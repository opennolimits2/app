#pragma once

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/sound_file.hpp"
#include "engine/sound_file_based_on_underlaying_sound_file.hpp"

#include <cstdint>

namespace engine {
struct MonoToStereoAdapterSoundFile : SoundFileBasedOnUnderlayingSoundFile {
    explicit MonoToStereoAdapterSoundFile(SoundFile* underlying);
    ~MonoToStereoAdapterSoundFile() override;
    IntrusivePointer<SoundFile> clone() const override;
    bool open() override;
    std::uint64_t read(std::uint64_t count, void* buffer) override;
    void close() override;
    SoundFormat format() const override;

    bool converting = false;
};
}
