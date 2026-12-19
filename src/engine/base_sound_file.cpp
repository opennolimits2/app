#include "engine/base_sound_file.hpp"

#include "engine/scalar_math.hpp"
#include "engine/sound_file.hpp"

#include <cstdint>

namespace engine {
void BaseSoundFile::reset() {
    error = false;
    end_reached = false;
    opened = false;
    sample_count = 0;
    sample_format.frequency = 0;
    sample_format.channels = 0;
    sample_format.bits = 0;
}

bool BaseSoundFile::is_opened() const {
    return opened;
}

bool BaseSoundFile::has_error() const {
    return error;
}

std::uint64_t BaseSoundFile::total_samples() const {
    return sample_count;
}

SoundFormat BaseSoundFile::format() const {
    return sample_format;
}
}
