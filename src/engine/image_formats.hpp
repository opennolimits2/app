#pragma once

#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/dictionary_entry.hpp"
#include "engine/file.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

enum class GifResult : std::int32_t {
    success = 0,
    not_a_gif = 2,
    truncated = -2,
    invalid_size = -4,
    unknown_block = -5,
    invalid_code_size = -6,
    out_of_memory = -7,
    code_size_out_of_range = -8,
    invalid_code = -9,
    compressed_size_too_large = -10,
};

namespace GIF {

struct Transparency {
    std::uint8_t index = 0;
    bool enabled = false;
};

void set_pixel(Bitmap* bitmap, std::int32_t x, std::int32_t y, std::uint32_t index, std::uint32_t const* palette, Transparency const* transparency);
std::uint32_t read_bits(std::uint32_t count, std::uint8_t const* data, std::size_t size, std::uint64_t* bit_position);
void append_code(std::int32_t code, DictionaryEntry const* dictionary, std::vector<std::uint8_t>* output);
GifResult decompress(std::uint8_t const* data, std::size_t size, std::uint32_t minimum_code_size, std::vector<std::uint8_t>* output);

}

}
