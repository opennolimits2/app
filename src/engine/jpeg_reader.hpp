#pragma once

#include "engine/bitmap_size.hpp"
#include "engine/jpeg.hpp"

#include <csetjmp>
#include <cstddef>
#include <cstdint>
#include <jpeglib.h>
#include <memory>

namespace engine {
struct JPEGReader {
    std::unique_ptr<JPEGDecompressionState> state;

    JPEGReader();
    JPEGReader(JPEGReader const&) = delete;
    JPEGReader& operator=(JPEGReader const&) = delete;
    ~JPEGReader();
    std::jmp_buf* jump_buffer();
    char const* error_message() const;
    void start(std::uint8_t const* data, std::size_t size);
    BitmapSize read_header();
    std::int32_t read_scanline();
    void copy_scanline(std::uint8_t* destination) const;
    void finish();

private:
    static void initialize_source(j_decompress_ptr decompress);
    static void skip_input_data(j_decompress_ptr decompress, long count);
    static void terminate_source(j_decompress_ptr decompress);
};
}
