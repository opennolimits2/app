#pragma once

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/sound_file.hpp"

#include <FLAC/stream_decoder.h>
#include <cstdint>
#include <vector>

namespace engine {
struct FlacSoundFileImplementation {
    std::uint64_t total_samples = 0;
    IntrusivePointer<File> file;
    FLAC__StreamDecoder* decoder = nullptr;
    std::vector<std::int16_t> samples;
    SoundFormat sample_format;
    bool error = false;
    bool has_stream_info = false;
    bool opened = false;
    bool at_start = false;
    bool stream_ended = false;

    explicit FlacSoundFileImplementation(File* source);
    FlacSoundFileImplementation(FlacSoundFileImplementation const&) = delete;
    FlacSoundFileImplementation& operator=(FlacSoundFileImplementation const&) = delete;
    ~FlacSoundFileImplementation();
    FLAC__StreamDecoderWriteStatus write(FLAC__StreamDecoder const* decoder, FLAC__Frame const* frame, FLAC__int32 const* const* buffer);
    void report_error(char const* message, char const* detail, std::uint64_t value);
    void handle_metadata(FLAC__StreamDecoder const* decoder, FLAC__StreamMetadata const* metadata);
};
}
