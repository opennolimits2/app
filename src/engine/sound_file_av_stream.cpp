#include "engine/sound_file_av_stream.hpp"

#include "engine/scalar_math.hpp"
#include "engine/sound_file.hpp"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <string>

namespace engine {
void SoundFileAVStream::name(std::string& text) {
    file->path().get_text(text);
}

bool SoundFileAVStream::open() {
    auto const opened = file->open();
    if (!opened) {
        return opened;
    }
    frequency = file->format().frequency;
    total_samples = file->total_samples();
    end_reached = false;
    return opened;
}

void SoundFileAVStream::close() {
    file->close();
    playing = false;
    end_reached = false;
    std::atomic_ref{played_samples}.store(0, std::memory_order_release);
    frequency = 0;
    total_samples = 0;
}

bool SoundFileAVStream::start() {
    if (!file->is_opened() || file->has_error()) {
        playing = false;
        return false;
    }
    auto const started = file->seek_to_start();
    std::atomic_ref{played_samples}.store(0, std::memory_order_release);
    end_reached = false;
    playing = started;
    return started;
}

std::int32_t SoundFileAVStream::read_audio(std::int32_t count, void* buffer) {
    if (count < 1) {
        return 0;
    }
    if (std::atomic_ref{played_samples}.load(std::memory_order_acquire) >= total_samples) {
        end_reached = true;
    }
    auto const read_count = file->read(static_cast<std::uint32_t>(count), buffer);
    if (static_cast<std::int32_t>(read_count) >= 1) {
        std::atomic_ref{played_samples}.fetch_add(read_count & 0xffffffffu, std::memory_order_acq_rel);
    }
    return static_cast<std::int32_t>(read_count);
}

bool SoundFileAVStream::is_opened() const {
    return frequency != 0;
}

void SoundFileAVStream::stop() {
    playing = false;
}

void SoundFileAVStream::set_paused(bool) {}

bool SoundFileAVStream::is_playing() const {
    return playing;
}

bool SoundFileAVStream::has_error() const {
    return file->has_error();
}

bool SoundFileAVStream::is_finished() const {
    return end_reached;
}

bool SoundFileAVStream::is_audio_finished() const {
    return end_reached;
}

AudioStreamFormat SoundFileAVStream::audio_format() {
    auto const format = file->format();
    return {.frequency = format.frequency, .bits = format.bits, .channels = format.channels};
}

double SoundFileAVStream::position_seconds() const {
    if (frequency == 0) {
        return 0;
    }
    auto const samples = std::atomic_ref{played_samples}.load(std::memory_order_acquire);
    return static_cast<double>(samples) / static_cast<double>(frequency);
}

SoundFileAVStream::SoundFileAVStream(SoundFile* sound_file) : file(IntrusivePointer<SoundFile>::retained(sound_file)) {}

SoundFileAVStream::~SoundFileAVStream() = default;
}
