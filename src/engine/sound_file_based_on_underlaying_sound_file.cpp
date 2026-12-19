#include "engine/sound_file_based_on_underlaying_sound_file.hpp"

#include "engine/scalar_math.hpp"
#include "engine/sound_file.hpp"

#include <cstdint>

namespace engine {
SoundFileBasedOnUnderlayingSoundFile::SoundFileBasedOnUnderlayingSoundFile(SoundFile* underlying)
    : underlaying(IntrusivePointer<SoundFile>::retained(underlying)) {}

SoundFileBasedOnUnderlayingSoundFile::~SoundFileBasedOnUnderlayingSoundFile() = default;

bool SoundFileBasedOnUnderlayingSoundFile::seek_to_start() {
    return underlaying->seek_to_start();
}

FilePath const& SoundFileBasedOnUnderlayingSoundFile::path() const {
    return underlaying->path();
}

bool SoundFileBasedOnUnderlayingSoundFile::is_opened() const {
    return underlaying->is_opened();
}

bool SoundFileBasedOnUnderlayingSoundFile::has_error() const {
    return underlaying->has_error();
}

std::uint64_t SoundFileBasedOnUnderlayingSoundFile::total_samples() const {
    return underlaying->total_samples();
}
}
