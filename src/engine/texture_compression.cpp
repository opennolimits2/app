#include "engine/bc4_block_job.hpp"
#include "engine/bc5_block_job.hpp"
#include "engine/dxt1_block_job.hpp"
#include "engine/dxt3_block_job.hpp"
#include "engine/dxt5_block_job.hpp"
#include "engine/texture_compression.hpp"

#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/scalar_math.hpp"
#include "engine/texture_creation.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>

namespace engine {

namespace {

constexpr std::int32_t BLOCK_EDGE = 4;
constexpr std::int32_t BYTES_PER_PIXEL = 4;
constexpr std::size_t BLOCK_ROW_BYTES = 16;

using BlockPixels = std::array<std::uint8_t, BLOCK_PIXEL_COUNT * BYTES_PER_PIXEL>;
using BlockColors = std::array<Vector4<float>, BLOCK_PIXEL_COUNT>;

template <typename Job, typename CompressBlock>
void compress_block_range(Job const& job, std::int32_t begin, std::int32_t end, CompressBlock compress_block) {
    for (auto index = begin; index < end; ++index) {
        auto const block_row = index / job.blocks_per_row;
        BlockPixels pixels = {};
        if (job.aligned) {
            auto const first_row = static_cast<std::int64_t>(block_row * BLOCK_EDGE);
            auto const column_bytes = static_cast<std::int64_t>(index * 16 - job.blocks_per_row * block_row * 16);
            for (std::int64_t line = 0; line < BLOCK_EDGE; ++line) {
                std::memcpy(pixels.data() + line * BLOCK_ROW_BYTES, job.source + job.pitch * (first_row + line) + column_bytes, BLOCK_ROW_BYTES);
            }
        } else {
            auto const first_column = index * BLOCK_EDGE - job.blocks_per_row * block_row * BLOCK_EDGE;
            for (std::int32_t line = 0; line < BLOCK_EDGE; ++line) {
                auto const row = std::min(block_row * BLOCK_EDGE + line, job.height - 1);
                auto const row_offset = static_cast<std::int64_t>(job.pitch * row);
                for (std::int32_t offset = 0; offset < BLOCK_EDGE; ++offset) {
                    auto const column = std::min(first_column + offset, job.width - 1);
                    std::memcpy(pixels.data() + (line * BLOCK_EDGE + offset) * BYTES_PER_PIXEL,
                                job.source + row_offset + static_cast<std::int64_t>(column) * BYTES_PER_PIXEL, BYTES_PER_PIXEL);
                }
            }
        }
        if (job.bgra) {
            for (std::size_t pixel = 0; pixel < BLOCK_PIXEL_COUNT; ++pixel) {
                std::swap(pixels[pixel * BYTES_PER_PIXEL], pixels[pixel * BYTES_PER_PIXEL + 2]);
            }
        }
        compress_block(reinterpret_cast<typename Job::Block*>(job.destination) + index, pixels.data());
    }
}

}

template <typename Job>
void compress_texture_blocks(bool bgra, std::int32_t width, std::int32_t height, std::uint8_t const* source, std::int32_t pitch, PixelFormat target_format,
                             TextureImage* output, bool parallel) {
    auto const blocks_per_row = (width + 3) / BLOCK_EDGE;
    auto const block_count = (height + 3) / BLOCK_EDGE * blocks_per_row;
    output->copy_data(static_cast<std::uint64_t>(static_cast<std::int64_t>(block_count) * static_cast<std::int64_t>(sizeof(typename Job::Block))), nullptr);
    output->describe(target_format, width, height, compute_pitch_width_bytes_for_tc_format(target_format, width));
    auto const job = Job::from({
        .blocks_per_row = blocks_per_row,
        .aligned = width >= BLOCK_EDGE && width % BLOCK_EDGE == 0 && height >= BLOCK_EDGE && height % BLOCK_EDGE == 0,
        .width = width,
        .height = height,
        .bgra = bgra,
        .pitch = pitch,
        .destination = output->stored_data(),
        .source = source,
    });
    ParallelOptions{.thread_count = parallel ? -1 : 1, .priority = parallel_priority()}.parallel_for(0, block_count,
                                                                                        [job](std::int32_t first_block, std::int32_t end_block) { job(first_block, end_block); });
}

Dxt1BlockJob Dxt1BlockJob::from(BlockJobSettings const& settings) {
    return {
        .blocks_per_row = settings.blocks_per_row,
        .aligned = settings.aligned,
        .source = settings.source,
        .pitch = settings.pitch,
        .destination = settings.destination,
        .bgra = settings.bgra,
        .height = settings.height,
        .width = settings.width,
    };
}

void Dxt1BlockJob::operator()(std::int32_t begin, std::int32_t end) const {
    compress_block_range(*this, begin, end, [](Block* block, std::uint8_t const* pixels) {
        BlockColors colors = {};
        for (std::size_t index = 0; index < BLOCK_PIXEL_COUNT; ++index) {
            auto const* pixel = pixels + index * BYTES_PER_PIXEL;
            colors[index] = {.x = normalized_byte(pixel[0]), .y = normalized_byte(pixel[1]), .z = normalized_byte(pixel[2]), .w = normalized_byte(pixel[3])};
        }
        block->encode(colors.data(), 0.5f, BlockCompressionFlag::dither_color);
    });
}

Dxt3BlockJob Dxt3BlockJob::from(BlockJobSettings const& settings) {
    return {
        .width = settings.width,
        .height = settings.height,
        .blocks_per_row = settings.blocks_per_row,
        .destination = settings.destination,
        .aligned = settings.aligned,
        .source = settings.source,
        .pitch = settings.pitch,
        .bgra = settings.bgra,
        .block_bytes = sizeof(Block),
    };
}

void Dxt3BlockJob::operator()(std::int32_t begin, std::int32_t end) const {
    compress_block_range(*this, begin, end, [](Block* block, std::uint8_t const* pixels) {
        BlockColors colors = {};
        for (std::size_t index = 0; index < BLOCK_PIXEL_COUNT; ++index) {
            auto const* pixel = pixels + index * BYTES_PER_PIXEL;
            colors[index] = {.x = normalized_byte(pixel[0]), .y = normalized_byte(pixel[1]), .z = normalized_byte(pixel[2]), .w = normalized_byte(pixel[3])};
        }
        block->encode(colors.data(), BlockCompressionFlag::dither_color);
    });
}

Dxt5BlockJob Dxt5BlockJob::from(BlockJobSettings const& settings) {
    return {
        .blocks_per_row = settings.blocks_per_row,
        .block_bytes = sizeof(Block),
        .aligned = settings.aligned,
        .width = settings.width,
        .height = settings.height,
        .bgra = settings.bgra,
        .pitch = settings.pitch,
        .destination = settings.destination,
        .source = settings.source,
    };
}

void Dxt5BlockJob::operator()(std::int32_t begin, std::int32_t end) const {
    compress_block_range(*this, begin, end, [](Block* block, std::uint8_t const* pixels) {
        BlockColors colors = {};
        for (std::size_t index = 0; index < BLOCK_PIXEL_COUNT; ++index) {
            auto const* pixel = pixels + index * BYTES_PER_PIXEL;
            colors[index] = {.x = normalized_byte(pixel[0]), .y = normalized_byte(pixel[1]), .z = normalized_byte(pixel[2]), .w = normalized_byte(pixel[3])};
        }
        block->encode(colors.data(), BlockCompressionFlag::dither_color);
    });
}

Bc4BlockJob Bc4BlockJob::from(BlockJobSettings const& settings) {
    return {
        .blocks_per_row = settings.blocks_per_row,
        .block_bytes = sizeof(Block),
        .aligned = settings.aligned,
        .width = settings.width,
        .height = settings.height,
        .bgra = settings.bgra,
        .pitch = settings.pitch,
        .destination = settings.destination,
        .source = settings.source,
    };
}

void Bc4BlockJob::operator()(std::int32_t begin, std::int32_t end) const {
    compress_block_range(*this, begin, end, [](Block* block, std::uint8_t const* pixels) {
        BlockColors colors = {};
        for (std::size_t index = 0; index < BLOCK_PIXEL_COUNT; ++index) {
            colors[index] = {.x = normalized_byte(pixels[index * BYTES_PER_PIXEL])};
        }
        encode_bc4(block, colors.data(), BlockCompressionFlag::dither_color);
    });
}

Bc5BlockJob Bc5BlockJob::from(BlockJobSettings const& settings) {
    return {
        .blocks_per_row = settings.blocks_per_row,
        .aligned = settings.aligned,
        .block_bytes = sizeof(Block),
        .width = settings.width,
        .height = settings.height,
        .bgra = settings.bgra,
        .pitch = settings.pitch,
        .destination = settings.destination,
        .source = settings.source,
    };
}

void Bc5BlockJob::operator()(std::int32_t begin, std::int32_t end) const {
    compress_block_range(*this, begin, end, [](Block* block, std::uint8_t const* pixels) {
        BlockColors colors = {};
        for (std::size_t index = 0; index < BLOCK_PIXEL_COUNT; ++index) {
            auto const* pixel = pixels + index * BYTES_PER_PIXEL;
            colors[index] = {.x = normalized_byte(pixel[0]), .y = normalized_byte(pixel[1])};
        }
        encode_bc5(block, colors.data(), BlockCompressionFlag::dither_color);
    });
}

template void compress_texture_blocks<Dxt1BlockJob>(bool, std::int32_t, std::int32_t, std::uint8_t const*, std::int32_t, PixelFormat, TextureImage*, bool);
template void compress_texture_blocks<Dxt3BlockJob>(bool, std::int32_t, std::int32_t, std::uint8_t const*, std::int32_t, PixelFormat, TextureImage*, bool);
template void compress_texture_blocks<Dxt5BlockJob>(bool, std::int32_t, std::int32_t, std::uint8_t const*, std::int32_t, PixelFormat, TextureImage*, bool);
template void compress_texture_blocks<Bc4BlockJob>(bool, std::int32_t, std::int32_t, std::uint8_t const*, std::int32_t, PixelFormat, TextureImage*, bool);
template void compress_texture_blocks<Bc5BlockJob>(bool, std::int32_t, std::int32_t, std::uint8_t const*, std::int32_t, PixelFormat, TextureImage*, bool);

}
