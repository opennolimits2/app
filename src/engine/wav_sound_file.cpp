#include "engine/wav_sound_file.hpp"

#include "engine/allege.hpp"
#include "engine/scalar_math.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>

namespace engine {
namespace {
constexpr std::uint32_t riff_tag = 0x46464952;
constexpr std::uint32_t wave_tag = 0x45564157;
constexpr std::uint32_t format_tag = 0x20746d66;
constexpr std::uint32_t data_tag = 0x61746164;
constexpr std::uint32_t sample_tag = 0x6c706d73;
constexpr std::uint32_t MINIMUM_FILE_SIZE = 0x2c;
constexpr std::uint32_t MINIMUM_FORMAT_SIZE = 0x10;
constexpr std::uint16_t integer_format = 1;
constexpr std::uint16_t float_format = 3;
constexpr std::uint16_t format_mask = 0xfffd;
constexpr std::uint8_t output_bits = 16;

}

bool WavSoundFile::read_tag(File& source, std::uint32_t& value) {
    return source.read(&value, 1, sizeof(value)) == sizeof(value);
}

bool WavSoundFile::read_chunk_header(File& source, std::uint32_t& tag, std::uint32_t& size) {
    if (!read_tag(source, tag)) {
        return false;
    }
    return read_tag(source, size);
}

bool WavSoundFile::read_loops(File& source, std::uint32_t& start, std::uint32_t& end) {
    if (!source.seek(0x1c, SeekOrigin::current)) {
        return false;
    }
    std::uint32_t loop_count = 0;
    if (!source.read_uint32(loop_count)) {
        return false;
    }
    if (!source.seek(4, SeekOrigin::current)) {
        return false;
    }
    if (loop_count == 0) {
        start = 0xffffffff;
        end = 0xffffffff;
        return true;
    }
    if (!source.seek(8, SeekOrigin::current)) {
        return false;
    }
    std::uint32_t value = 0;
    if (!source.read_uint32(value)) {
        return false;
    }
    start = value;
    if (!source.read_uint32(value)) {
        return false;
    }
    end = value;
    return true;
}

std::int16_t WavSoundFile::rounded_float_sample(float value) {
    auto const scaled = value * 32767.0f;
    auto const offset = !(scaled >= 0.0f) ? -0.49999988f : 0.5f;
    return static_cast<std::int16_t>(clamped(static_cast<std::int32_t>(scaled + offset), INT16_MIN, INT16_MAX));
}

std::int16_t WavSoundFile::rounded_double_sample(double value) {
    auto const scaled = value * 32767.0;
    auto const offset = !(scaled >= 0.0) ? -0x1.ffffffffffffcp-2 : 0.5;
    return static_cast<std::int16_t>(clamped(static_cast<std::int32_t>(scaled + offset), INT16_MIN, INT16_MAX));
}

template <std::size_t input_bytes, std::size_t skipped_bytes>
std::uint64_t WavSoundFile::truncate_to_sixteen_bits(File& source, std::uint8_t channels, void* buffer, std::uint64_t count) {
    auto const total = std::uint64_t{channels} * count;
    auto* const output = static_cast<std::uint8_t*>(buffer);
    std::uint64_t processed = 0;
    for (; processed != total; ++processed) {
        std::array<std::uint8_t, 8> sample;
        if (source.read(sample.data(), input_bytes, 1) != 1) {
            break;
        }
        std::memcpy(output + 2 * processed, sample.data() + skipped_bytes, 2);
    }
    return processed / channels;
}

template <typename Input, std::int16_t (*convert)(Input)>
std::uint64_t WavSoundFile::convert_floating_point(File& source, std::uint8_t channels, void* buffer, std::uint64_t count) {
    auto const total = std::uint64_t{channels} * count;
    auto* const output = static_cast<std::int16_t*>(buffer);
    std::uint64_t processed = 0;
    for (; processed != total; ++processed) {
        Input value;
        if (source.read(&value, sizeof(Input), 1) != 1) {
            break;
        }
        std::int16_t const sample = convert(value);
        std::memcpy(output + processed, &sample, sizeof(sample));
    }
    return processed / channels;
}

void WavSoundFile::reset_after_failure() {
    if (file == nullptr) {
        return;
    }
    file->close();
    reset();
    data_position = 0;
    remaining_samples = 0;
    bytes_per_frame = 0;
    loop_start = 0xffffffff;
    loop_end = 0xffffffff;
    sample_encoding = WavSampleEncoding::unknown;
    error = true;
}

bool WavSoundFile::select_encoding(std::uint16_t bits, std::uint16_t tag) {
    auto const channels = sample_format.channels;
    struct Encoding {
        std::uint16_t bits;
        std::uint16_t tag;
        WavSampleEncoding encoding;
        std::uint8_t output_bits;
        std::uint32_t bytes_per_sample;
    };
    constexpr std::array<Encoding, 6> ENCODINGS = {{
        {8, integer_format, WavSampleEncoding::integer_8, 8, 1},
        {16, integer_format, WavSampleEncoding::integer_16, output_bits, 2},
        {24, integer_format, WavSampleEncoding::integer_24, output_bits, 3},
        {32, integer_format, WavSampleEncoding::integer_32, output_bits, 4},
        {32, float_format, WavSampleEncoding::float_32, output_bits, 4},
        {64, float_format, WavSampleEncoding::float_64, output_bits, 8},
    }};
    for (auto const& candidate : ENCODINGS) {
        if (candidate.bits == bits && candidate.tag == tag) {
            sample_encoding = candidate.encoding;
            sample_format.bits = candidate.output_bits;
            bytes_per_frame = candidate.bytes_per_sample * channels;
            return true;
        }
    }
    return false;
}

WavSoundFile::WavSoundFile(File* source) : file(IntrusivePointer<File>::retained(source)) {}

WavSoundFile::~WavSoundFile() = default;

IntrusivePointer<SoundFile> WavSoundFile::clone() const {
    auto const cloned = file->clone();
    return IntrusivePointer<SoundFile>{new WavSoundFile(cloned.get())};
}

FilePath const& WavSoundFile::path() const {
    return file->path();
}

bool WavSoundFile::open() {
    if (opened || !file->open_for_reading()) {
        reset_after_failure();
        return false;
    }
    auto const size = static_cast<std::uint64_t>(file->size());
    if (size < MINIMUM_FILE_SIZE) {
        reset_after_failure();
        return false;
    }
    std::uint32_t tag = 0;
    std::uint32_t chunk_size = 0;
    if (!read_chunk_header(*file, tag, chunk_size) || tag != riff_tag || chunk_size < 4 || size - 8 != chunk_size) {
        reset_after_failure();
        return false;
    }
    if (!read_tag(*file, tag) || tag != wave_tag) {
        reset_after_failure();
        return false;
    }
    auto remaining = size - 12;
    while (true) {
        if (!read_chunk_header(*file, tag, chunk_size)) {
            reset_after_failure();
            return false;
        }
        remaining -= 8;
        if (tag == format_tag) {
            break;
        }
        if (!file->seek(chunk_size, SeekOrigin::current)) {
            reset_after_failure();
            return false;
        }
        remaining -= chunk_size;
    }
    if (chunk_size < MINIMUM_FORMAT_SIZE) {
        reset_after_failure();
        return false;
    }
    std::uint16_t encoding_tag = 0;
    if (!file->read_uint16(encoding_tag) || (encoding_tag & format_mask) != integer_format) {
        reset_after_failure();
        return false;
    }
    std::uint16_t channels = 0;
    if (!file->read_uint16(channels) || (channels != 1 && channels != 2)) {
        reset_after_failure();
        return false;
    }
    sample_format.channels = static_cast<std::uint8_t>(channels);
    if (!file->read_uint32(sample_format.frequency)) {
        reset_after_failure();
        return false;
    }
    file->seek(4, SeekOrigin::current);
    file->seek(2, SeekOrigin::current);
    std::uint16_t bits = 0;
    if (!file->read_uint16(bits) || !select_encoding(bits, encoding_tag)) {
        reset_after_failure();
        return false;
    }
    auto const format_remainder = chunk_size - MINIMUM_FORMAT_SIZE;
    if (format_remainder != 0) {
        file->seek(format_remainder, SeekOrigin::current);
    }
    auto available = remaining - chunk_size;
    while (true) {
        if (!read_chunk_header(*file, tag, chunk_size)) {
            reset_after_failure();
            return false;
        }
        auto const after_header = available - 8;
        if (tag == data_tag) {
            if (after_header < chunk_size) {
                reset_after_failure();
                return false;
            }
            auto const position = static_cast<std::uint64_t>(file->tell());
            auto const samples = std::uint64_t{chunk_size / bytes_per_frame};
            sample_count = samples;
            data_position = position;
            remaining_samples = samples;
            opened = true;
            error = false;
            return true;
        }
        if (tag == sample_tag) {
            auto const position = static_cast<std::uint64_t>(file->tell());
            if (!read_loops(*file, loop_start, loop_end)) {
                reset_after_failure();
                return false;
            }
            file->seek(static_cast<std::int64_t>(position + chunk_size), SeekOrigin::begin);
            available = after_header - chunk_size;
            continue;
        }
        if (!file->seek(chunk_size, SeekOrigin::current)) {
            reset_after_failure();
            return false;
        }
        available = after_header - chunk_size;
    }
}

std::uint64_t WavSoundFile::convert_samples(void* buffer, std::uint64_t count) {
    auto const channels = sample_format.channels;
    switch (sample_encoding) {
    case WavSampleEncoding::integer_8:
    case WavSampleEncoding::integer_16:
        return file->read(buffer, bytes_per_frame, count);
    case WavSampleEncoding::integer_24:
        ASSERT(sample_format.bits == output_bits);
        return truncate_to_sixteen_bits<3, 1>(*file, channels, buffer, count);
    case WavSampleEncoding::integer_32:
        ASSERT(sample_format.bits == output_bits);
        return truncate_to_sixteen_bits<4, 2>(*file, channels, buffer, count);
    case WavSampleEncoding::float_32:
        ASSERT(sample_format.bits == output_bits);
        return convert_floating_point<float, &WavSoundFile::rounded_float_sample>(*file, channels, buffer, count);
    case WavSampleEncoding::float_64:
        ASSERT(sample_format.bits == output_bits);
        return convert_floating_point<double, &WavSoundFile::rounded_double_sample>(*file, channels, buffer, count);
    case WavSampleEncoding::unknown:
        break;
    }
    return 0;
}

std::uint64_t WavSoundFile::read(std::uint64_t count, void* buffer) {
    if (!opened) {
        return 0;
    }
    auto const finish = [&](std::uint64_t result) {
        end_reached = true;
        remaining_samples = 0;
        return result;
    };
    if (remaining_samples >= count) {
        remaining_samples -= count;
        if (buffer != nullptr) {
            auto const converted = convert_samples(buffer, count);
            if (converted != count) {
                error = true;
            }
            return converted;
        }
        if (file->seek(static_cast<std::int64_t>(std::uint64_t{bytes_per_frame} * count), SeekOrigin::current)) {
            return count;
        }
        error = true;
        return 0;
    }
    if (buffer == nullptr) {
        if (!file->seek(static_cast<std::int64_t>(remaining_samples * bytes_per_frame), SeekOrigin::current)) {
            error = true;
            return finish(0);
        }
        return finish(remaining_samples);
    }
    auto const converted = convert_samples(buffer, remaining_samples);
    if (converted != remaining_samples) {
        error = true;
    }
    return finish(converted);
}

bool WavSoundFile::seek_to_start() {
    if (error || !opened) {
        return false;
    }
    if (!file->seek(static_cast<std::int64_t>(data_position), SeekOrigin::begin)) {
        error = true;
        return false;
    }
    remaining_samples = sample_count;
    end_reached = false;
    return true;
}

void WavSoundFile::close() {
    if (!opened) {
        return;
    }
    file->close();
    reset();
    data_position = 0;
    remaining_samples = 0;
    bytes_per_frame = 0;
    loop_start = 0xffffffff;
    loop_end = 0xffffffff;
    sample_encoding = WavSampleEncoding::unknown;
}
}
