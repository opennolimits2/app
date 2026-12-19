#pragma once

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/sound_file.hpp"

#include <cstdint>

namespace engine {
struct SoundFileBasedOnUnderlayingSoundFile : SoundFile {
    explicit SoundFileBasedOnUnderlayingSoundFile(SoundFile* underlying);
    ~SoundFileBasedOnUnderlayingSoundFile() override;
    bool seek_to_start() override;
    FilePath const& path() const override;
    bool is_opened() const override;
    bool has_error() const override;
    std::uint64_t total_samples() const override;

    IntrusivePointer<SoundFile> underlaying;

protected:
    template <typename Adapter>
    static bool open_adapter(Adapter* adapter, std::uint8_t converted_channels);
    template <typename Adapter>
    static void close_adapter(Adapter* adapter);
};
}
