#include "engine/cube_map.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/bitmap_conversion.hpp"
#include "engine/compression.hpp"
#include "engine/csv_helper.hpp"
#include "engine/dds_file.hpp"
#include "engine/dds_image_level.hpp"
#include "engine/engine.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/renderer.hpp"
#include "engine/string_tools.hpp"
#include "engine/zipfile/archive_gzip.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace engine {
namespace {
constexpr std::int32_t SIDES = 6;
constexpr std::size_t RGBA8_CHANNELS = 4;
constexpr std::size_t FLOAT_CHANNELS = 3;
constexpr std::uint32_t PIXEL_ALIGNMENT = 16;

constexpr float BLUR_WEIGHT = 0.25f;

using Color = std::array<float, FLOAT_CHANNELS>;

Color load_color(float const* values, std::int64_t offset) {
    return {values[offset], values[offset + 1], values[offset + 2]};
}

void store_row_blur(float* values, std::int64_t offset, Color const& center, Color const& left, Color const& right) {
    for (std::size_t channel = 0; channel < FLOAT_CHANNELS; ++channel) {
        values[offset + static_cast<std::int64_t>(channel)] = (center[channel] + center[channel] + left[channel] + right[channel]) * BLUR_WEIGHT;
    }
}

void store_column_blur(float* values, std::int64_t offset, Color const& center, Color const& top, Color const& bottom) {
    for (std::size_t channel = 0; channel < FLOAT_CHANNELS; ++channel) {
        values[offset + static_cast<std::int64_t>(channel)] = (bottom[channel] + (top[channel] + (center[channel] + center[channel]))) * BLUR_WEIGHT;
    }
}

std::int64_t pixel_offset(std::int32_t index) {
    return std::int64_t{index * static_cast<std::int32_t>(FLOAT_CHANNELS)};
}

std::uint32_t channel(std::uint32_t pixel, std::uint32_t shift) {
    return (pixel >> shift) & 0xff;
}

std::uint32_t pack_pixel(std::uint32_t red, std::uint32_t green, std::uint32_t blue, std::uint32_t alpha) {
    return red | green << 8 | blue << 16 | alpha << 24;
}

struct SeamLevel {
    std::uint8_t* pixels = nullptr;
    std::int32_t size = 0;

    std::uint32_t load(std::int32_t index) const {
        std::uint32_t pixel = 0;
        std::memcpy(&pixel, pixels + std::int64_t{index} * std::int64_t{RGBA8_CHANNELS}, sizeof(pixel));
        return pixel;
    }

    void store(std::int32_t index, std::uint32_t pixel) const {
        std::memcpy(pixels + std::int64_t{index} * std::int64_t{RGBA8_CHANNELS}, &pixel, sizeof(pixel));
    }

    std::int32_t index(std::int32_t side, std::int32_t x, std::int32_t y) const {
        return (side * size + y) * size + x;
    }

    std::int32_t neighbor(std::int32_t side, std::int32_t x, std::int32_t y) const {
        return CubeMap::neighbor_pixel_index(size, side, x, y);
    }

    void blend(std::int32_t first, std::int32_t second) const {
        auto const a = load(first);
        auto const b = load(second);
        auto const average = [&](std::uint32_t shift) { return (channel(a, shift) + channel(b, shift)) >> 1; };
        auto const pixel = pack_pixel(average(0), average(8), average(16), average(24));
        store(first, pixel);
        store(second, pixel);
    }

    void blend(std::int32_t first, std::int32_t second, std::int32_t third) const {
        auto const a = load(first);
        auto const b = load(second);
        auto const c = load(third);
        auto const average = [&](std::uint32_t shift) { return (channel(a, shift) + channel(b, shift) + channel(c, shift)) / 3; };
        auto const pixel = pack_pixel(average(0), average(8), average(16), average(24));
        store(first, pixel);
        store(second, pixel);
        store(third, pixel);
    }

    void blend_faces() const {
        std::array<std::uint32_t, SIDES> face_pixels = {};
        for (std::int32_t side = 0; side < SIDES; ++side) {
            face_pixels[static_cast<std::size_t>(side)] = load(side);
        }
        auto const average = [&](std::uint32_t shift) {
            std::uint32_t sum = 0;
            for (auto const pixel : face_pixels) {
                sum += channel(pixel, shift);
            }
            return sum / static_cast<std::uint32_t>(SIDES);
        };
        auto const pixel = pack_pixel(average(0), average(8), average(16), average(24));
        for (std::int32_t side = 0; side < SIDES; ++side) {
            store(side, pixel);
        }
    }

    void blend_edges() const {
        auto const last = size - 1;
        for (std::int32_t side = 0; side < 2; ++side) {
            blend(index(side, 0, 0), neighbor(side, -1, 0), neighbor(side, 0, -1));
            blend(index(side, 0, last), neighbor(side, -1, last), neighbor(side, 0, size));
            blend(index(side, last, 0), neighbor(side, size, 0), neighbor(side, last, -1));
            blend(index(side, last, last), neighbor(side, size, last), neighbor(side, last, size));
            for (std::int32_t position = 1; position < last; ++position) {
                blend(index(side, position, 0), neighbor(side, position, -1));
                blend(index(side, position, last), neighbor(side, position, size));
                blend(index(side, 0, position), neighbor(side, -1, position));
                blend(index(side, last, position), neighbor(side, size, position));
            }
        }
        for (auto side = 4; side < SIDES; ++side) {
            for (std::int32_t position = 1; position < last; ++position) {
                blend(index(side, position, 0), neighbor(side, position, -1));
                blend(index(side, position, last), neighbor(side, position, size));
            }
        }
    }
};
}

CubeMap::~CubeMap() {
    free_aligned_elements(pixels);
}

bool CubeMap::load(JobState* job_state, FilePath const& path) {
    auto extension = path.extension();
    to_lower(extension);
    auto const compressed = extension == ".gz";
    auto file = job_state->open_file(path, false);
    if (file == nullptr) {
        return false;
    }
    if (compressed) {
        file = zipfile::create_file_from_gz(file.get());
        if (file == nullptr) {
            job_state->capture_system_error();
            job_state->add_error("cannot create file from .gz");
            return false;
        }
    }
    DDSFile dds;
    if (dds.load(file.get()) != 0) {
        job_state->capture_system_error();
        job_state->add_error("cannot load dds file");
        return false;
    }
    if (dds.type != DDSTextureType::cube_map || static_cast<std::int32_t>(dds.images.size()) != SIDES) {
        return false;
    }
    auto const edge = dds.width;
    if (dds.height != edge || !std::has_single_bit(static_cast<std::uint32_t>(edge))) {
        return false;
    }
    auto const format = dds.format;
    if (format < DDSFormat::bgrx8 || format > DDSFormat::bgr8) {
        return false;
    }
    allocate(edge, PixelFormat::rgba8);
    for (std::int32_t side = 0; side < SIDES; ++side) {
        auto const* image = dds.image(static_cast<std::size_t>(side));
        auto* const destination = face(side, 0);
        decode_dds_image(format, &image->levels[0].size, image->levels[0].data_size, image->levels[0].data, destination);
    }
    compute_mipmaps();
    return true;
}

void CubeMap::allocate(std::int32_t edge, PixelFormat format) {
    if (auto* const previous = pixels; previous != nullptr) {
        aligned_element_count(previous);
        free_aligned_elements(previous);
        pixels = nullptr;
    }
    float_pixels.clear();
    face_size = 0;
    float_size = 0;
    pix_format = format;
    size = edge;
    num_mipmaps = 0;
    std::uint64_t texels = 0;
    if (edge != 0) {
        std::uint8_t levels = 0;
        auto level = static_cast<std::uint64_t>(std::int64_t{edge});
        while (true) {
            texels = level * level + texels;
            ++levels;
            auto const previous_level = level;
            level >>= 1;
            if (previous_level <= 1) {
                break;
            }
        }
        num_mipmaps = levels;
        texels *= static_cast<std::uint64_t>(SIDES);
    }
    std::uint64_t bytes_per_pixel = 0;
    if (format == PixelFormat::rgba8) {
        bytes_per_pixel = RGBA8_CHANNELS;
    } else if (format == PixelFormat::rgba16_float) {
        bytes_per_pixel = 8;
    } else {
        ASSERT(false);
    }
    auto const face_pixels = static_cast<std::uint32_t>(edge * edge);
    face_size = bytes_per_pixel * face_pixels;
    auto const total_bytes = texels * bytes_per_pixel;
    float_size = std::uint64_t{face_pixels} * static_cast<std::uint64_t>(SIDES) * FLOAT_CHANNELS * sizeof(float);
    allocated_size = total_bytes;
    if (allocated_size == 0) {
        pixels = nullptr;
        return;
    }
    pixels = static_cast<std::uint8_t*>(allocate_aligned_elements(PIXEL_ALIGNMENT, 1, allocated_size));
    for (std::uint64_t index = 0; index < allocated_size; ++index) {
        pixels[index] = static_cast<std::uint8_t>(index);
    }
}

std::uint8_t* CubeMap::face(std::int32_t side, std::int32_t mipmap) const {
    ASSERT(static_cast<std::uint32_t>(side) < static_cast<std::uint32_t>(SIDES));
    ASSERT(mipmap >= 0 && num_mipmaps > static_cast<std::uint32_t>(mipmap));
    std::uint64_t offset = 0;
    auto level_size = face_size;
    for (auto level = mipmap; level != 0; --level) {
        offset = level_size * SIDES + offset;
        level_size >>= 2;
    }
    return pixels + (level_size * static_cast<std::uint32_t>(side) + offset);
}

void CubeMap::compute_mipmaps() const {
    ASSERT(pix_format == PixelFormat::rgba8);

    auto level_size = static_cast<std::uint32_t>(size);
    if (size < 2) {
        return;
    }
    auto* level = pixels;
    while (true) {
        auto const level_pixels = level_size * level_size;
        auto* const next_level = level + std::int64_t{static_cast<std::int32_t>(level_pixels * SIDES)} * static_cast<std::int64_t>(RGBA8_CHANNELS);
        auto const half = level_size >> 1;
        auto const half_pixels = half * half;
        auto const rows = half > 1 ? half : 1;
        auto const source_row_bytes = level_size * RGBA8_CHANNELS;
        auto const destination_row_bytes = half * RGBA8_CHANNELS;
        for (std::uint32_t side = 0; side < static_cast<std::uint32_t>(SIDES); ++side) {
            auto const* source = level + std::uint64_t{level_pixels * side} * RGBA8_CHANNELS;
            auto* destination = next_level + std::uint64_t{half_pixels * side} * RGBA8_CHANNELS;
            for (std::uint32_t row = 0; row < rows; ++row) {
                auto const* upper = source + row * 2 * source_row_bytes;
                auto const* lower = upper + source_row_bytes;
                auto* output = destination + row * destination_row_bytes;
                for (std::uint32_t column = 0; column < rows; ++column) {
                    auto const left = column * 2 * RGBA8_CHANNELS;
                    auto const right = left + RGBA8_CHANNELS;
                    for (std::size_t channel = 0; channel < RGBA8_CHANNELS; ++channel) {
                        auto const sum = upper[right + channel] + upper[left + channel] + lower[left + channel] + lower[right + channel];
                        output[column * RGBA8_CHANNELS + channel] = static_cast<std::uint8_t>(static_cast<std::uint32_t>(sum) >> 2);
                    }
                }
            }
        }
        level = next_level;
        auto const previous = level_size;
        level_size = half;
        if (previous < 4) {
            return;
        }
    }
}

void CubeMap::convert_to_float_rgb() {
    ASSERT(pix_format == PixelFormat::rgba8);

    auto const count = std::int64_t{size} * size * SIDES;
    if (static_cast<std::uint32_t>(count) == 0) {
        return;
    }
    auto const& table = BitmapConversion::srgb_to_linear_table();
    float_pixels.resize(static_cast<std::size_t>(count) * FLOAT_CHANNELS);
    auto* const values = float_pixels.data();
    for (auto remaining = static_cast<std::uint64_t>(count); remaining != 0; --remaining) {
        auto const pixel = remaining - 1;
        auto const red = pixels[pixel * RGBA8_CHANNELS];
        auto const green = pixels[pixel * RGBA8_CHANNELS + 1];
        auto const blue = pixels[pixel * RGBA8_CHANNELS + 2];
        values[pixel * FLOAT_CHANNELS] = table[red];
        values[pixel * FLOAT_CHANNELS + 1] = table[green];
        values[pixel * FLOAT_CHANNELS + 2] = table[blue];
    }
}

void CubeMap::convert_to_rgba8() const {
    ASSERT(pix_format == PixelFormat::rgba8);

    auto const count = std::int64_t{size} * size * SIDES;
    if (static_cast<std::uint32_t>(count) == 0) {
        return;
    }
    auto const* values = float_pixels.data();
    auto* output = pixels;
    for (auto remaining = static_cast<std::uint64_t>(count); remaining != 0; --remaining) {
        auto const red = values[0];
        auto const green = values[1];
        auto const blue = values[2];
        output[0] = BitmapConversion::linear_to_srgb_byte(red);
        output[1] = BitmapConversion::linear_to_srgb_byte(green);
        output[2] = BitmapConversion::linear_to_srgb_byte(blue);
        output[3] = 0xff;
        values += FLOAT_CHANNELS;
        output += RGBA8_CHANNELS;
    }
}

void CubeMap::blur() {
    auto const edge = size;
    auto* const values = float_pixels.data();
    auto* const temporary = float_size == 0 ? nullptr : static_cast<float*>(allocate_aligned_memory(float_size));
    for (std::int32_t side = 0; side < SIDES; ++side) {
        blur_rows(side, edge, values, temporary);
    }
    for (std::int32_t side = 0; side < SIDES; ++side) {
        blur_columns(side, edge, temporary, values);
    }
    if (temporary != nullptr) {
        free_aligned_memory(temporary);
    }
}

void CubeMap::low_pass_filter_cube_image_parallel_threaded() {
    auto const edge = size;
    auto* const values = float_pixels.data();
    auto* const temporary = float_size == 0 ? nullptr : static_cast<float*>(allocate_aligned_memory(float_size));
    ParallelOptions const options = {.thread_count = engine_thread_count, .priority = parallel_priority()};
    ParallelRangeBody const rows = [edge, values, temporary](std::int32_t begin, std::int32_t end) {
        for (auto side = begin; side < end; ++side) {
            blur_rows(side, edge, values, temporary);
        }
    };
    options.parallel_for(0, SIDES, rows);
    ParallelRangeBody const columns = [edge, temporary, values](std::int32_t begin, std::int32_t end) {
        for (auto side = begin; side < end; ++side) {
            blur_columns(side, edge, temporary, values);
        }
    };
    options.parallel_for(0, SIDES, columns);
    if (temporary != nullptr) {
        free_aligned_memory(temporary);
    }
}

void CubeMap::fix_seams() const {
    ASSERT(pix_format == PixelFormat::rgba8);

    auto* level = pixels;
    auto edge = size;
    while (edge != 0) {
        SeamLevel const seams = {.pixels = level, .size = edge};
        if (edge == 1) {
            seams.blend_faces();
        } else {
            seams.blend_edges();
        }
        level += std::int64_t{edge * edge * SIDES} * std::int64_t{RGBA8_CHANNELS};
        edge >>= 1;
    }
}

std::int32_t CubeMap::neighbor_pixel_index(std::int32_t size, std::int32_t side, std::int32_t x, std::int32_t y) {
    if (size < 1 || static_cast<std::uint32_t>(side) > 5) {
        return 0;
    }
    auto const last = size - 1;
    switch (side) {
    case 0:
        if (x == -1) {
            return (y + 4 * size) * size + size - 1;
        }
        if (x == size) {
            return (5 * size + y) * size;
        }
        if (y == -1) {
            return (last + 2 * size - x) * size + last;
        }
        if (y == size) {
            return (3 * size + x) * size + size - 1;
        }
        return 0;
    case 1:
        if (x == -1) {
            return (5 * size + y) * size + size - 1;
        }
        if (x == size) {
            return (y + 4 * size) * size;
        }
        if (y == -1) {
            return (x + 2 * size) * size;
        }
        if (y == size) {
            return (4 * size - x - 1) * size;
        }
        return 0;
    case 2:
        if (x == -1) {
            return size * size + y;
        }
        if (x == size) {
            return size - y - 1;
        }
        if (y == -1) {
            return size - x - 1 + 5 * size * size;
        }
        if (y == size) {
            return x + 4 * size * size;
        }
        return 0;
    case 3:
        if (x == -1) {
            return (last + size) * size + (last - y);
        }
        if (x == size) {
            return last * size + y;
        }
        if (y == -1) {
            return (5 * size - 1) * size + x;
        }
        if (y == size) {
            return (5 * size + last) * size + (last - x);
        }
        return 0;
    case 4:
        if (x == -1) {
            return (y + size) * size + size - 1;
        }
        if (x == size) {
            return y * size;
        }
        if (y == -1) {
            return (3 * size - 1) * size + x;
        }
        if (y == size) {
            return 3 * size * size + x;
        }
        return 0;
    default:
        if (x == -1) {
            return y * size + size - 1;
        }
        if (x == size) {
            return (y + size) * size;
        }
        if (y == -1) {
            return size - 1 - x + 2 * size * size;
        }
        if (y == size) {
            return (3 * size + last) * size + (last - x);
        }
        return 0;
    }
}

void CubeMap::blur_rows(std::int32_t side, std::int32_t size, float const* source, float* destination) {
    if (size < 1) {
        return;
    }
    for (std::int32_t row = 0; row < size; ++row) {
        auto const row_offset = std::int64_t{(size * side + row) * (3 * size)};
        auto left = load_color(source, pixel_offset(neighbor_pixel_index(size, side, -1, row)));
        auto center = load_color(source, row_offset);
        for (std::int32_t column = 0; column < size - 1; ++column) {
            auto const offset = row_offset + std::int64_t{column} * static_cast<std::int64_t>(FLOAT_CHANNELS);
            auto const right = load_color(source, offset + static_cast<std::int64_t>(FLOAT_CHANNELS));
            store_row_blur(destination, offset, center, left, right);
            left = center;
            center = right;
        }
        auto const right = load_color(source, pixel_offset(neighbor_pixel_index(size, side, size, row)));
        store_row_blur(destination, row_offset + std::int64_t{size - 1} * static_cast<std::int64_t>(FLOAT_CHANNELS), center, left, right);
    }
}

void CubeMap::blur_columns(std::int32_t side, std::int32_t size, float const* source, float* destination) {
    if (size < 1) {
        return;
    }
    auto const row_floats = std::int64_t{3 * size};
    for (std::int32_t column = 0; column < size; ++column) {
        auto const column_offset = pixel_offset(size * size * side + column);
        auto top = load_color(source, pixel_offset(neighbor_pixel_index(size, side, column, -1)));
        auto center = load_color(source, column_offset);
        for (std::int32_t row = 0; row < size - 1; ++row) {
            auto const offset = column_offset + std::int64_t{row} * row_floats;
            auto const bottom = load_color(source, offset + row_floats);
            store_column_blur(destination, offset, center, top, bottom);
            top = center;
            center = bottom;
        }
        auto const bottom = load_color(source, pixel_offset(neighbor_pixel_index(size, side, column, size)));
        store_column_blur(destination, column_offset + std::int64_t{size - 1} * row_floats, center, top, bottom);
    }
}
}
