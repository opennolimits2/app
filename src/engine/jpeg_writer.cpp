#include "engine/jpeg_writer.hpp"

#include "engine/file.hpp"
#include "engine/jpeg.hpp"

#include <csetjmp>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
namespace {
constexpr std::size_t INITIAL_DESTINATION_CAPACITY = 0x400;

JPEGMemoryDestination& memory_destination(j_compress_ptr compress) {
    return *reinterpret_cast<JPEGMemoryDestination*>(compress->dest);
}

void cap_quantization_value(JQUANT_TBL* table, std::uint16_t limit) {
    if (table != nullptr && table->quantval[0] > limit) {
        table->quantval[0] = limit;
    }
}

void reduce_quantization_value(JQUANT_TBL* table, std::uint16_t threshold, std::uint16_t replacement) {
    if (table != nullptr && table->quantval[0] >= threshold) {
        table->quantval[0] = replacement;
    }
}

void mark_table_sent(JHUFF_TBL* table) {
    if (table != nullptr) {
        table->sent_table = TRUE;
    }
}
}

void JPEGWriter::initialize_destination(j_compress_ptr compress) {
    auto& destination = memory_destination(compress);
    destination.length = 0;
    if (destination.buffer.empty()) {
        destination.buffer.resize(INITIAL_DESTINATION_CAPACITY);
    }
    destination.manager.next_output_byte = destination.buffer.data();
    destination.manager.free_in_buffer = destination.buffer.size();
    destination.chunk_capacity = destination.buffer.size();
}

boolean JPEGWriter::empty_output_buffer(j_compress_ptr compress) {
    auto& destination = memory_destination(compress);
    destination.length = destination.length + destination.chunk_capacity;
    auto const capacity = static_cast<std::uint64_t>(static_cast<float>(destination.buffer.size()) * 1.5f) + 0x400;
    destination.buffer.resize(capacity);
    auto const length = destination.length;
    destination.manager.next_output_byte = destination.buffer.data() + length;
    destination.manager.free_in_buffer = capacity - length;
    destination.chunk_capacity = capacity - length;
    return TRUE;
}

void JPEGWriter::terminate_destination(j_compress_ptr compress) {
    auto& destination = memory_destination(compress);
    auto const free_bytes = destination.manager.free_in_buffer;
    destination.length = destination.length + (destination.chunk_capacity - free_bytes);
    destination.chunk_capacity = free_bytes;
}

void JPEGWriter::limit_quantization_tables(jpeg_compress_struct& compress, std::int32_t quality) {
    auto const first_limit = static_cast<std::uint16_t>(quality <= 39 ? 2 : 1);
    auto const other_limit = static_cast<std::uint16_t>(quality <= 29 ? 7 : 6);
    auto* const tables = compress.quant_tbl_ptrs;
    cap_quantization_value(tables[0], first_limit);
    if (quality >= 90) {
        reduce_quantization_value(tables[1], 4, 3);
        reduce_quantization_value(tables[2], 4, 3);
        reduce_quantization_value(tables[3], 4, 3);
    } else if (quality >= 70) {
        reduce_quantization_value(tables[1], 5, 4);
        reduce_quantization_value(tables[2], 5, 4);
        reduce_quantization_value(tables[3], 5, 4);
    } else if (quality > 49) {
        reduce_quantization_value(tables[1], 6, 5);
        reduce_quantization_value(tables[2], 6, 5);
        reduce_quantization_value(tables[3], 6, 5);
    } else {
        cap_quantization_value(tables[1], other_limit);
        cap_quantization_value(tables[2], other_limit);
        cap_quantization_value(tables[3], other_limit);
    }
}

JPEGWriter::~JPEGWriter() {
    jpeg_destroy_compress(&state->compress);
}

std::jmp_buf* JPEGWriter::jump_buffer() {
    return &state->error.jump_buffer;
}

char const* JPEGWriter::error_message() const {
    return state->error.message.data();
}

void JPEGWriter::start(std::int32_t width, std::int32_t height, std::int32_t quality, bool subsample_chroma, bool limit_quantization) {
    auto& compress = state->compress;
    jpeg_CreateCompress(&compress, JPEG_LIB_VERSION, sizeof(jpeg_compress_struct));
    auto& destination = state->destination;
    destination.manager.init_destination = &initialize_destination;
    destination.manager.empty_output_buffer = &empty_output_buffer;
    destination.manager.term_destination = &terminate_destination;
    compress.dest = &destination.manager;
    compress.image_width = static_cast<JDIMENSION>(width);
    compress.image_height = static_cast<JDIMENSION>(height);
    compress.input_components = 3;
    compress.in_color_space = JCS_RGB;
    jpeg_set_defaults(&compress);
    jpeg_set_quality(&compress, quality, TRUE);
    if (limit_quantization) {
        limit_quantization_tables(compress, quality);
    }
    if (subsample_chroma) {
        jpeg_set_colorspace(&compress, JCS_YCbCr);
        auto* const components = compress.comp_info;
        components[0].h_samp_factor = 2;
        components[0].v_samp_factor = 1;
        components[1].h_samp_factor = 1;
        components[1].v_samp_factor = 1;
        components[2].h_samp_factor = 1;
        components[2].v_samp_factor = 1;
        compress.write_JFIF_header = FALSE;
        mark_table_sent(compress.dc_huff_tbl_ptrs[0]);
        mark_table_sent(compress.ac_huff_tbl_ptrs[0]);
        mark_table_sent(compress.dc_huff_tbl_ptrs[1]);
        mark_table_sent(compress.ac_huff_tbl_ptrs[1]);
        mark_table_sent(compress.dc_huff_tbl_ptrs[2]);
        mark_table_sent(compress.ac_huff_tbl_ptrs[2]);
        mark_table_sent(compress.dc_huff_tbl_ptrs[3]);
        mark_table_sent(compress.ac_huff_tbl_ptrs[3]);
        jpeg_start_compress(&compress, FALSE);
    } else {
        jpeg_start_compress(&compress, TRUE);
    }
    state->scanline = std::vector<std::uint8_t>(static_cast<std::size_t>(static_cast<std::int64_t>(width * 3)));
    state->width = width;
}

void JPEGWriter::write_scanline(std::uint8_t const* pixels) {
    auto* const row = state->scanline.data();
    auto const width = state->width;
    for (std::int32_t pixel = 0; pixel < width; ++pixel) {
        row[pixel * 3] = pixels[pixel * 4];
        row[pixel * 3 + 1] = pixels[pixel * 4 + 1];
        row[pixel * 3 + 2] = pixels[pixel * 4 + 2];
    }
    JSAMPROW rows[1] = {row};
    jpeg_write_scanlines(&state->compress, rows, 1);
}

void JPEGWriter::finish() {
    jpeg_finish_compress(&state->compress);
}

void JPEGWriter::output(std::uint8_t** data, std::size_t* size) const {
    *data = state->destination.buffer.data();
    *size = state->destination.length;
}
}
