#pragma once

#include "engine/audio_only_av_stream.hpp"
#include "engine/av_stream.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/sound_file.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace engine {
struct SoundFileAVStream : AudioOnlyAVStream {
    explicit SoundFileAVStream(SoundFile* sound_file);
    ~SoundFileAVStream() override;
    void name(std::string& text) override;
    bool open() override;
    bool is_opened() const override;
    void close() override;
    bool start() override;
    void stop() override;
    void set_paused(bool paused) override;
    bool is_playing() const override;
    bool has_error() const override;
    bool is_finished() const override;
    bool is_audio_finished() const override;
    AudioStreamFormat audio_format() override;
    double position_seconds() const override;
    std::int32_t read_audio(std::int32_t count, void* buffer) override;

    IntrusivePointer<SoundFile> file;
    mutable std::uint64_t played_samples = 0;
    std::uint64_t total_samples = 0;
    std::uint32_t frequency = 0;
    bool playing = false;
    bool end_reached = false;
};
}
