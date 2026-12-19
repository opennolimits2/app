#pragma once

#include "engine/base_sound_file.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/sound_file.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

enum class WavSampleEncoding : std::uint8_t {
    unknown,
    integer_8,
    integer_16,
    integer_24,
    integer_32,
    float_32,
    float_64,
};

struct WavSoundFile : BaseSoundFile {
    explicit WavSoundFile(File* source);
    ~WavSoundFile() override;
    IntrusivePointer<SoundFile> clone() const override;
    bool open() override;
    std::uint64_t read(std::uint64_t count, void* buffer) override;
    bool seek_to_start() override;
    void close() override;
    FilePath const& path() const override;

    std::uint64_t convert_samples(void* buffer, std::uint64_t count);

    IntrusivePointer<File> file;
    std::uint64_t data_position = 0;
    std::uint64_t remaining_samples = 0;
    std::uint32_t bytes_per_frame = 0;
    std::uint32_t loop_start = 0xffffffff;
    std::uint32_t loop_end = 0xffffffff;
    WavSampleEncoding sample_encoding = WavSampleEncoding::unknown;
    void reset_after_failure();
    bool select_encoding(std::uint16_t bits, std::uint16_t tag);

private:
    static bool read_tag(File& source, std::uint32_t& value);
    static bool read_chunk_header(File& source, std::uint32_t& tag, std::uint32_t& size);
    static bool read_loops(File& source, std::uint32_t& start, std::uint32_t& end);
    static std::int16_t rounded_float_sample(float value);
    static std::int16_t rounded_double_sample(double value);
    template <std::size_t input_bytes, std::size_t skipped_bytes>
    static std::uint64_t truncate_to_sixteen_bits(File& source, std::uint8_t channels, void* buffer, std::uint64_t count);
    template <typename Input, std::int16_t (*convert)(Input)>
    static std::uint64_t convert_floating_point(File& source, std::uint8_t channels, void* buffer, std::uint64_t count);
};


}
