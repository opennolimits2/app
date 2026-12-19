#pragma once

#include "engine/bitmap.hpp"
#include "engine/jpeg.hpp"

#include <csetjmp>
#include <cstddef>
#include <cstdint>
#include <jpeglib.h>
#include <memory>

namespace engine {
struct JPEGWriter {
    std::unique_ptr<JPEGCompressionState> state;

    JPEGWriter();
    JPEGWriter(JPEGWriter const&) = delete;
    JPEGWriter& operator=(JPEGWriter const&) = delete;
    ~JPEGWriter();
    std::jmp_buf* jump_buffer();
    char const* error_message() const;
    void start(std::int32_t width, std::int32_t height, std::int32_t quality, bool subsample_chroma, bool limit_quantization);
    void write_scanline(std::uint8_t const* pixels);
    void finish();
    void output(std::uint8_t** data, std::size_t* size) const;

private:
    static void initialize_destination(j_compress_ptr compress);
    static boolean empty_output_buffer(j_compress_ptr compress);
    static void terminate_destination(j_compress_ptr compress);
    static void limit_quantization_tables(jpeg_compress_struct& compress, std::int32_t quality);
};
}
