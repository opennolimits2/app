#include "engine/flac_sound_file.hpp"

#include "engine/flac_sound_file_implementation.hpp"

#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace engine {

FlacSoundFile::FlacSoundFile(File* source) {
    implementation = std::make_unique<FlacSoundFileImplementation>(source);
}

FlacSoundFile::~FlacSoundFile() = default;

IntrusivePointer<SoundFile> FlacSoundFile::clone() const {
    auto const cloned = implementation->file->clone();
    return IntrusivePointer<SoundFile>{new FlacSoundFile(cloned.get())};
}

FilePath const& FlacSoundFile::path() const {
    return implementation->file->path();
}

bool FlacSoundFile::open() {
    FlacSoundFile::close();
    if (!implementation->file->open_for_reading()) {
        return false;
    }
    auto* const state = implementation.get();
    auto* const created_decoder = FLAC__stream_decoder_new();
    auto* const previous = std::exchange(state->decoder, created_decoder);
    if (previous != nullptr) {
        FLAC__stream_decoder_delete(previous);
    }
    auto* const client = implementation.get();
    auto const status = FLAC__stream_decoder_init_stream(client->decoder, &flac_read_callback, &flac_seek_callback, &flac_tell_callback,
                                                         &flac_length_callback, &flac_eof_callback, &flac_write_callback,
                                                         &flac_metadata_callback, &flac_error_callback, client);
    if (status != FLAC__STREAM_DECODER_INIT_STATUS_OK) {
        return false;
    }
    if (!FLAC__stream_decoder_process_until_end_of_metadata(implementation->decoder)) {
        return false;
    }
    auto* const opened_state = implementation.get();
    if (!opened_state->has_stream_info || opened_state->error) {
        return false;
    }
    opened_state->opened = true;
    opened_state->at_start = true;
    return true;
}

std::uint64_t FlacSoundFile::read(std::uint64_t count, void* buffer) {
    auto* destination = static_cast<std::int16_t*>(buffer);
    auto* const state = implementation.get();
    if (!state->opened) {
        return 0;
    }
    state->at_start = false;
    std::uint32_t const channels = state->sample_format.channels;
    if (channels == 0) {
        return 0;
    }
    std::uint64_t frames_read = 0;
    while (frames_read < count) {
        auto available = state->samples.size();
        bool stop = false;
        if (available < channels) {
            while (true) {
                auto const result = FLAC__stream_decoder_process_single(state->decoder);
                stop = result == 0;
                available = state->samples.size();
                if (available >= channels || result == 0) {
                    break;
                }
                if (state->stream_ended || state->error || state->file->end_of_file()) {
                    stop = false;
                    break;
                }
            }
        }
        if (available < channels) {
            return frames_read;
        }
        auto const frames_available = available / channels;
        auto const frames_wanted = count - frames_read;
        auto const frames_taken = frames_available < frames_wanted ? frames_available : frames_wanted;
        if (frames_taken != 0) {
            auto const* const source = state->samples.data();
            std::uint64_t source_index = 0;
            for (std::uint64_t frame_index = 0; frame_index != frames_taken; ++frame_index) {
                for (std::uint32_t channel = 0; channel != channels; ++channel) {
                    *destination++ = source[source_index++];
                }
            }
            state->samples.erase(state->samples.begin(), state->samples.begin() + static_cast<std::ptrdiff_t>(source_index));
        }
        frames_read += frames_taken;
        if (stop) {
            return frames_read;
        }
    }
    return frames_read;
}

bool FlacSoundFile::seek_to_start() {
    auto* const state = implementation.get();
    if (!state->opened) {
        return false;
    }
    if (state->at_start) {
        return true;
    }
    state->samples.clear();
    if (!FLAC__stream_decoder_seek_absolute(implementation->decoder, 0)) {
        return false;
    }
    implementation->at_start = true;
    implementation->stream_ended = false;
    return true;
}

void FlacSoundFile::close() {
    auto* const state = implementation.get();
    auto* const released = std::exchange(state->decoder, nullptr);
    if (released != nullptr) {
        FLAC__stream_decoder_delete(released);
    }
    state->sample_format.frequency = 0;
    state->sample_format.channels = 0;
    state->sample_format.bits = 0;
    state->stream_ended = false;
    state->error = false;
    state->has_stream_info = false;
    state->opened = false;
    state->at_start = false;
    state->samples.clear();
    state->total_samples = 0;
    auto* const file = implementation->file.get();
    if (file->is_opened()) {
        file->close();
    }
}

bool FlacSoundFile::is_opened() const {
    return implementation->opened;
}

bool FlacSoundFile::has_error() const {
    return implementation->error;
}

std::uint64_t FlacSoundFile::total_samples() const {
    return implementation->total_samples;
}

SoundFormat FlacSoundFile::format() const {
    return implementation->sample_format;
}

FLAC__StreamDecoderReadStatus flac_read_callback(FLAC__StreamDecoder const*, FLAC__byte* buffer, std::size_t* bytes, void* client) {
    auto* const state = static_cast<FlacSoundFileImplementation*>(client);
    if (state->error) {
        return FLAC__STREAM_DECODER_READ_STATUS_ABORT;
    }
    auto const requested = *bytes;
    if (requested == 0) {
        return FLAC__STREAM_DECODER_READ_STATUS_ABORT;
    }
    if (state->file->end_of_file()) {
        *bytes = 0;
        state->stream_ended = true;
        return FLAC__STREAM_DECODER_READ_STATUS_END_OF_STREAM;
    }
    *bytes = state->file->read(buffer, 1, requested);
    if (state->file->has_error()) {
        state->stream_ended = true;
        return FLAC__STREAM_DECODER_READ_STATUS_ABORT;
    }
    if (*bytes == 0) {
        state->stream_ended = true;
        return FLAC__STREAM_DECODER_READ_STATUS_END_OF_STREAM;
    }
    return FLAC__STREAM_DECODER_READ_STATUS_CONTINUE;
}

FLAC__StreamDecoderSeekStatus flac_seek_callback(FLAC__StreamDecoder const*, FLAC__uint64 absolute_byte_offset, void* client) {
    auto* const file = static_cast<FlacSoundFileImplementation*>(client)->file.get();
    if (!file->is_opened()) {
        return FLAC__STREAM_DECODER_SEEK_STATUS_ERROR;
    }
    return file->seek(static_cast<std::int64_t>(absolute_byte_offset), SeekOrigin::begin) ? FLAC__STREAM_DECODER_SEEK_STATUS_OK
                                                                                            : FLAC__STREAM_DECODER_SEEK_STATUS_ERROR;
}

FLAC__StreamDecoderTellStatus flac_tell_callback(FLAC__StreamDecoder const*, FLAC__uint64* absolute_byte_offset, void* client) {
    auto* const file = static_cast<FlacSoundFileImplementation*>(client)->file.get();
    if (!file->is_opened()) {
        return FLAC__STREAM_DECODER_TELL_STATUS_ERROR;
    }
    auto const position = file->tell();
    if (position < 0) {
        return FLAC__STREAM_DECODER_TELL_STATUS_ERROR;
    }
    *absolute_byte_offset = static_cast<FLAC__uint64>(position);
    return FLAC__STREAM_DECODER_TELL_STATUS_OK;
}

FLAC__StreamDecoderLengthStatus flac_length_callback(FLAC__StreamDecoder const*, FLAC__uint64* stream_length, void* client) {
    auto* const file = static_cast<FlacSoundFileImplementation*>(client)->file.get();
    if (!file->is_opened()) {
        return FLAC__STREAM_DECODER_LENGTH_STATUS_ERROR;
    }
    auto const size = file->size();
    if (size < 1) {
        return FLAC__STREAM_DECODER_LENGTH_STATUS_ERROR;
    }
    *stream_length = static_cast<FLAC__uint64>(size);
    return FLAC__STREAM_DECODER_LENGTH_STATUS_OK;
}

FLAC__bool flac_eof_callback(FLAC__StreamDecoder const*, void* client) {
    auto* const file = static_cast<FlacSoundFileImplementation*>(client)->file.get();
    if (!file->is_opened()) {
        return true;
    }
    return file->end_of_file();
}

FLAC__StreamDecoderWriteStatus flac_write_callback(FLAC__StreamDecoder const* decoder, FLAC__Frame const* frame,
                                                   FLAC__int32 const* const* buffer, void* client) {
    return static_cast<FlacSoundFileImplementation*>(client)->write(decoder, frame, buffer);
}

void flac_metadata_callback(FLAC__StreamDecoder const* decoder, FLAC__StreamMetadata const* metadata, void* client) {
    static_cast<FlacSoundFileImplementation*>(client)->handle_metadata(decoder, metadata);
}

void flac_error_callback(FLAC__StreamDecoder const*, FLAC__StreamDecoderErrorStatus status, void* client) {
    static_cast<FlacSoundFileImplementation*>(client)->report_error("error in stream", "errorStatus=", static_cast<std::uint32_t>(status));
}
}
