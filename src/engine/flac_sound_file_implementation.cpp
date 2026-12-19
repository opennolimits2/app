#include "engine/flac_sound_file_implementation.hpp"

#include "engine/log_function.hpp"

#include <cinttypes>
#include <cstdint>
#include <string>

namespace engine {
namespace {
constexpr std::uint32_t SUPPORTED_CHANNEL_LIMIT = 1;

constexpr std::uint32_t supported_bits_without_extension_flag = 0x10;

constexpr std::uint32_t extension_flag_mask = 0xfffffff7;

constexpr std::uint64_t SAMPLE_COUNT_OFFSET = 0xffffffff00000001ull;
}

FlacSoundFileImplementation::FlacSoundFileImplementation(File* source) : file(IntrusivePointer<File>::retained(source)) {}

FlacSoundFileImplementation::~FlacSoundFileImplementation() {
    if (decoder != nullptr) {
        FLAC__stream_decoder_delete(decoder);
    }
}

FLAC__StreamDecoderWriteStatus FlacSoundFileImplementation::write(FLAC__StreamDecoder const*, FLAC__Frame const* frame,
                                                                  FLAC__int32 const* const* buffer) {
    if (error) {
        return FLAC__STREAM_DECODER_WRITE_STATUS_ABORT;
    }
    if (!has_stream_info) {
        report_error("write callback without stream info", nullptr, 0);
        return FLAC__STREAM_DECODER_WRITE_STATUS_ABORT;
    }
    std::uint32_t const frame_channels = frame->header.channels;
    std::uint32_t const channels = sample_format.channels;
    if (frame_channels != channels) {
        report_error("write: unexpected number of channels", nullptr, 0);
        return FLAC__STREAM_DECODER_WRITE_STATUS_ABORT;
    }
    std::uint32_t const block_size = frame->header.blocksize;
    auto const stored = samples.size();
    samples.reserve(stored + static_cast<std::uint32_t>(block_size * frame_channels));
    if (sample_format.bits == 16) {
        if (block_size == 0 || channels == 0) {
            return FLAC__STREAM_DECODER_WRITE_STATUS_CONTINUE;
        }
        for (std::uint64_t sample_index = 0; sample_index != block_size; ++sample_index) {
            for (std::uint64_t channel = 0; channel != frame_channels; ++channel) {
                samples.push_back(static_cast<std::int16_t>(buffer[channel][sample_index]));
            }
        }
        return FLAC__STREAM_DECODER_WRITE_STATUS_CONTINUE;
    }
    if (sample_format.bits != 24) {
        return FLAC__STREAM_DECODER_WRITE_STATUS_CONTINUE;
    }
    if (block_size == 0 || channels == 0) {
        return FLAC__STREAM_DECODER_WRITE_STATUS_CONTINUE;
    }
    for (std::uint64_t sample_index = 0; sample_index != block_size; ++sample_index) {
        for (std::uint64_t channel = 0; channel != frame_channels; ++channel) {
            samples.push_back(static_cast<std::int16_t>(static_cast<std::uint32_t>(buffer[channel][sample_index]) >> 8));
        }
    }
    return FLAC__STREAM_DECODER_WRITE_STATUS_CONTINUE;
}

void FlacSoundFileImplementation::report_error(char const* message, char const* detail, std::uint64_t value) {
    if (error) {
        return;
    }
    error = true;
    std::string path_text;
    if (detail == nullptr) {
        file->path().get_text(path_text);
        log_error("%s: %s\n", path_text.c_str(), message);
        return;
    }
    file->path().get_text(path_text);
    log_error("%s: %s (%s%" PRIu64 ")\n", path_text.c_str(), message, detail, value);
}

void FlacSoundFileImplementation::handle_metadata(FLAC__StreamDecoder const*, FLAC__StreamMetadata const* metadata) {
    if (error) {
        return;
    }
    if (metadata->type != FLAC__METADATA_TYPE_STREAMINFO) {
        return;
    }
    if (has_stream_info) {
        report_error("multiple stream infos", nullptr, 0);
        return;
    }
    has_stream_info = true;
    auto const& info = metadata->data.stream_info;
    std::uint32_t const channels = info.channels;
    if (channels - 1 > SUPPORTED_CHANNEL_LIMIT) {
        report_error("unsupported number of channels", "channels=", channels);
        return;
    }
    std::uint32_t const bits = info.bits_per_sample;
    if ((bits & extension_flag_mask) != supported_bits_without_extension_flag) {
        report_error("unsupported bits per sample", "bits=", bits);
        return;
    }
    std::uint32_t const rate = info.sample_rate;
    if (rate == 0) {
        report_error("unsupported sample rate", "rate=", 0);
        return;
    }
    std::uint64_t const total = info.total_samples;
    if (total + SAMPLE_COUNT_OFFSET <= SAMPLE_COUNT_OFFSET) {
        report_error("unsupported number of samples", "total_sample=", total);
        return;
    }
    sample_format.bits = static_cast<std::uint8_t>(bits);
    sample_format.channels = static_cast<std::uint8_t>(channels);
    sample_format.frequency = rate;
    total_samples = total;
}
}
