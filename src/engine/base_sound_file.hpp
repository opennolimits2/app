#pragma once

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/sound_file.hpp"

#include <cstdint>

namespace engine {
struct BaseSoundFile : SoundFile {
    void reset();
    bool is_opened() const override;
    bool has_error() const override;
    std::uint64_t total_samples() const override;
    SoundFormat format() const override;

    std::uint64_t sample_count = 0;
    SoundFormat sample_format;
    bool error = false;
    bool end_reached = false;
    bool opened = false;
};
}
