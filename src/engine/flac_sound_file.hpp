#pragma once

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/flac_sound_file_implementation.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/sound_file.hpp"

#include <FLAC/stream_decoder.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct FlacSoundFile : SoundFile {
    explicit FlacSoundFile(File* source);
    ~FlacSoundFile() override;
    IntrusivePointer<SoundFile> clone() const override;
    bool open() override;
    std::uint64_t read(std::uint64_t count, void* buffer) override;
    bool seek_to_start() override;
    void close() override;
    FilePath const& path() const override;
    bool is_opened() const override;
    bool has_error() const override;
    std::uint64_t total_samples() const override;
    SoundFormat format() const override;

    std::unique_ptr<FlacSoundFileImplementation> implementation;
};

FLAC__StreamDecoderReadStatus flac_read_callback(FLAC__StreamDecoder const* decoder, FLAC__byte* buffer, std::size_t* bytes, void* client);
FLAC__StreamDecoderSeekStatus flac_seek_callback(FLAC__StreamDecoder const* decoder, FLAC__uint64 absolute_byte_offset, void* client);
FLAC__StreamDecoderTellStatus flac_tell_callback(FLAC__StreamDecoder const* decoder, FLAC__uint64* absolute_byte_offset, void* client);
FLAC__StreamDecoderLengthStatus flac_length_callback(FLAC__StreamDecoder const* decoder, FLAC__uint64* stream_length, void* client);
FLAC__bool flac_eof_callback(FLAC__StreamDecoder const* decoder, void* client);
FLAC__StreamDecoderWriteStatus flac_write_callback(FLAC__StreamDecoder const* decoder, FLAC__Frame const* frame,
                                                   FLAC__int32 const* const* buffer, void* client);
void flac_metadata_callback(FLAC__StreamDecoder const* decoder, FLAC__StreamMetadata const* metadata, void* client);
void flac_error_callback(FLAC__StreamDecoder const* decoder, FLAC__StreamDecoderErrorStatus status, void* client);

}
