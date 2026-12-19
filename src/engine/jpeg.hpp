#pragma once

#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/bitmap_size.hpp"

#include <array>
#include <csetjmp>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>

#include <jpeglib.h>

namespace engine {

struct File;

struct JPEGErrorManager {
    jpeg_error_mgr manager;
    std::jmp_buf jump_buffer;
    std::array<char, JMSG_LENGTH_MAX> message;
};

struct JPEGMemorySource {
    jpeg_source_mgr manager;
    std::uint8_t const* data;
    std::size_t size;
    std::size_t delivered;
    std::array<std::uint8_t, 2> end_of_image;
};

struct JPEGDecompressionState {
    jpeg_decompress_struct decompress;
    JPEGErrorManager error;
    JPEGMemorySource source;
    std::vector<std::uint8_t> scanline;
};

struct JPEGMemoryDestination {
    jpeg_destination_mgr manager;
    std::vector<std::uint8_t> buffer;
    std::size_t length;
    std::size_t chunk_capacity;
};

struct JPEGCompressionState {
    jpeg_compress_struct compress;
    JPEGErrorManager error;
    JPEGMemoryDestination destination;
    std::vector<std::uint8_t> scanline;
    std::int32_t width;
};

void log_jpeg_load_error(char const* message);

}
