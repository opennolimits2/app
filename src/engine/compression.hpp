#pragma once

#include "engine/file.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

struct z_stream_s;

namespace engine {
struct Crc32;

enum class CompressionFormat : std::int32_t {
    zlib = 0,
    raw_deflate = 1,
    gzip = 2,
};

inline constexpr std::size_t COMPRESSION_BUFFER_SIZE = 0x1000;

struct FileCompression {
    std::array<std::uint8_t, COMPRESSION_BUFFER_SIZE> input_buffer;
    std::uint64_t input_size = 0;
    std::array<std::uint8_t, COMPRESSION_BUFFER_SIZE> output_buffer;
    std::uint64_t output_buffer_size = 0;
    std::uint8_t xor_key = 0;
    bool failed = false;

    bool decompress(File* source, std::int64_t compressed_size, File* target, CompressionFormat format);
    bool compress(File* source, File* target, CompressionFormat format, std::int64_t* compressed_size, std::int64_t* uncompressed_size,
                  std::uint32_t* crc);
    std::int64_t deflate_source(File* source, File* target, z_stream_s& stream, std::int64_t source_size, Crc32* checksum);
};
}
