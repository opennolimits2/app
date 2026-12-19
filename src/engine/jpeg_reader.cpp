#include "engine/jpeg_reader.hpp"

#include "engine/file.hpp"
#include "engine/jpeg.hpp"

#include <array>
#include <csetjmp>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
namespace {
constexpr std::size_t END_OF_IMAGE_SIZE = 2;

constexpr std::array<std::uint8_t, END_OF_IMAGE_SIZE> END_OF_IMAGE_MARKER = {0xff, 0xd9};

JPEGMemorySource& memory_source(j_decompress_ptr decompress) {
    return *reinterpret_cast<JPEGMemorySource*>(decompress->src);
}

boolean fill_input_buffer(j_decompress_ptr decompress) {
    auto& source = memory_source(decompress);
    if (source.delivered < source.size) {
        source.manager.next_input_byte = source.data;
        source.manager.bytes_in_buffer = source.size;
        source.delivered = source.size;
        return TRUE;
    }
    source.end_of_image = END_OF_IMAGE_MARKER;
    source.manager.next_input_byte = source.end_of_image.data();
    source.manager.bytes_in_buffer = END_OF_IMAGE_SIZE;
    return TRUE;
}
}

void JPEGReader::initialize_source(j_decompress_ptr decompress) {
    memory_source(decompress).delivered = 0;
}

void JPEGReader::skip_input_data(j_decompress_ptr decompress, long count) {
    if (count < 1) {
        return;
    }
    auto& source = memory_source(decompress);
    while (count > static_cast<long>(source.manager.bytes_in_buffer)) {
        count = count - static_cast<long>(source.manager.bytes_in_buffer);
        fill_input_buffer(decompress);
    }
    source.manager.next_input_byte = source.manager.next_input_byte + count;
    source.manager.bytes_in_buffer = source.manager.bytes_in_buffer - static_cast<std::size_t>(count);
}

void JPEGReader::terminate_source(j_decompress_ptr) {}

JPEGReader::~JPEGReader() {
    jpeg_destroy_decompress(&state->decompress);
}

std::jmp_buf* JPEGReader::jump_buffer() {
    return &state->error.jump_buffer;
}

char const* JPEGReader::error_message() const {
    return state->error.message.data();
}

void JPEGReader::start(std::uint8_t const* data, std::size_t size) {
    auto& decompress = state->decompress;
    jpeg_CreateDecompress(&decompress, JPEG_LIB_VERSION, sizeof(jpeg_decompress_struct));
    auto& source = state->source;
    source.data = data;
    source.size = size;
    source.manager.init_source = &initialize_source;
    source.manager.fill_input_buffer = &fill_input_buffer;
    source.manager.skip_input_data = &skip_input_data;
    source.manager.term_source = &terminate_source;
    source.manager.resync_to_restart = &jpeg_resync_to_restart;
    source.manager.next_input_byte = nullptr;
    source.manager.bytes_in_buffer = 0;
    decompress.src = &source.manager;
}

BitmapSize JPEGReader::read_header() {
    auto& decompress = state->decompress;
    jpeg_read_header(&decompress, TRUE);
    decompress.out_color_space = JCS_RGB;
    decompress.quantize_colors = FALSE;
    jpeg_start_decompress(&decompress);
    auto const line_size = static_cast<std::uint32_t>(decompress.output_components) * decompress.output_width;
    state->scanline = std::vector<std::uint8_t>(line_size);
    return BitmapSize{.width = static_cast<std::int32_t>(decompress.output_width), .height = static_cast<std::int32_t>(decompress.output_height)};
}

std::int32_t JPEGReader::read_scanline() {
    auto& decompress = state->decompress;
    auto const line = static_cast<std::int32_t>(decompress.output_scanline);
    if (line < static_cast<std::int32_t>(decompress.output_height)) {
        JSAMPROW row = state->scanline.data();
        jpeg_read_scanlines(&decompress, &row, 1);
    }
    return line;
}

void JPEGReader::finish() {
    jpeg_finish_decompress(&state->decompress);
}

void JPEGReader::copy_scanline(std::uint8_t* destination) const {
    auto const width = static_cast<std::int32_t>(state->decompress.output_width);
    auto const components = state->decompress.output_components;
    auto const* source = state->scanline.data();
    if (components == 3) {
        if (width < 1) {
            return;
        }
        for (std::uint32_t pixel = 0; pixel < static_cast<std::uint32_t>(width); ++pixel) {
            destination[pixel * 4] = source[pixel * 3];
            destination[pixel * 4 + 1] = source[pixel * 3 + 1];
            destination[pixel * 4 + 2] = source[pixel * 3 + 2];
            destination[pixel * 4 + 3] = 0xff;
        }
        return;
    }
    if (components < 4 || width < 1) {
        return;
    }
    auto const stride = static_cast<std::uint32_t>(components);
    for (std::uint32_t pixel = 0; pixel < static_cast<std::uint32_t>(width); ++pixel) {
        auto const* input = source + static_cast<std::uint64_t>(pixel) * stride;
        destination[pixel * 4] = input[0];
        destination[pixel * 4 + 1] = input[1];
        destination[pixel * 4 + 2] = input[2];
        destination[pixel * 4 + 3] = input[3];
    }
}
}
