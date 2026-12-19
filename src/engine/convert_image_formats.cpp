#include "engine/texture_creation.hpp"

#include "engine/bc4_block_job.hpp"
#include "engine/bc5_block_job.hpp"
#include "engine/dxt1_block_job.hpp"
#include "engine/dxt3_block_job.hpp"
#include "engine/dxt5_block_job.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/texture_compression.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

namespace engine {

namespace {

constexpr std::size_t MESSAGE_CAPACITY = 0x100;
constexpr float MAXIMUM_CHANNEL = 255.0f;
constexpr std::int32_t RED_CHANNEL = 0;
constexpr std::int32_t GREEN_CHANNEL = 1;
constexpr std::int32_t BLUE_CHANNEL = 2;

struct Source {
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::uint8_t const* data = nullptr;
    std::int32_t pitch = 0;
    std::uint64_t data_size = 0;
    TextureImage* output = nullptr;
    bool parallel = false;

    bool share_data(PixelFormat target) const;
    bool share_block_data(PixelFormat target, std::int32_t block_pitch) const;
    bool compress_blocks(bool bgra, PixelFormat target) const;
    bool convert_from_rgb(PixelFormat target) const;
    bool convert_to_float(PixelFormat target) const;
    bool convert_from_bgra(PixelFormat target) const;
    bool convert_supported(PixelFormat source_format, PixelFormat target) const;

private:
    static std::int32_t block_row_bytes(std::int32_t row_width, std::int32_t bytes_per_block);
};

void store_description(TextureImage* output, PixelFormat format, std::int32_t width, std::int32_t height, std::int32_t pitch) {
    output->format = format;
    output->size = {.width = width, .height = height};
    output->pitch = pitch;
}

bool Source::share_data(PixelFormat target) const {
    output->reference_data(data_size, data);
    store_description(output, target, width, height, pitch);
    return true;
}

bool Source::share_block_data(PixelFormat target, std::int32_t block_pitch) const {
    output->reference_data(data_size, data);
    store_description(output, target, width, height, block_pitch);
    return true;
}

std::int32_t Source::block_row_bytes(std::int32_t row_width, std::int32_t bytes_per_block) {
    auto const blocks = (row_width + 3) / 4;
    return (blocks > 1 ? blocks : 1) * bytes_per_block;
}

bool Source::compress_blocks(bool bgra, PixelFormat target) const {
    switch (target) {
        case PixelFormat::dxt1:
            compress_texture_blocks<Dxt1BlockJob>(bgra, width, height, data, pitch, target, output, parallel);
            return true;
        case PixelFormat::dxt3:
            compress_texture_blocks<Dxt3BlockJob>(bgra, width, height, data, pitch, target, output, parallel);
            return true;
        case PixelFormat::dxt5:
            compress_texture_blocks<Dxt5BlockJob>(bgra, width, height, data, pitch, target, output, parallel);
            return true;
        case PixelFormat::bc4:
            compress_texture_blocks<Bc4BlockJob>(bgra, width, height, data, pitch, target, output, parallel);
            return true;
        case PixelFormat::bc5:
            compress_texture_blocks<Bc5BlockJob>(bgra, width, height, data, pitch, target, output, parallel);
            return true;
        default:
            return false;
    }
}

bool Source::convert_from_rgb(PixelFormat target) const {
    switch (target) {
        case PixelFormat::luminance8:
        case PixelFormat::r8:
            extract_channel(RED_CHANNEL, width, height, data, pitch, target, output);
            return true;
        case PixelFormat::luminance8_alpha8:
        case PixelFormat::bgr5x1:
        case PixelFormat::bgr5a1:
            reduce_color_format(false, width, height, data, pitch, target, output);
            return true;
        case PixelFormat::rg8:
            extract_two_channels(RED_CHANNEL, GREEN_CHANNEL, width, height, data, pitch, target, output);
            return true;
        case PixelFormat::rgbx8:
        case PixelFormat::rgba8:
            return share_data(target);
        case PixelFormat::bgra8:
            swap_red_and_blue_channels(width, height, data, pitch, target, output);
            return true;
        default:
            return compress_blocks(false, target);
    }
}

bool Source::convert_to_float(PixelFormat target) const {
    auto const row_floats = width * 4;
    output->copy_data(static_cast<std::uint64_t>(static_cast<std::int64_t>(row_floats * height)) * 4, nullptr);
    auto* const destination_bytes = output->stored_data();
    if (height >= 1 && width >= 1) {
        auto const* row = data;
        for (std::int32_t y = 0; y < height; ++y) {
            auto* const destination = reinterpret_cast<float*>(destination_bytes) + static_cast<std::int32_t>(row_floats * y);
            auto const* pixel = row;
            for (std::int32_t x = 0; x < width; ++x, pixel += 4) {
                destination[0] = static_cast<float>(pixel[2]) / MAXIMUM_CHANNEL;
                destination[1] = static_cast<float>(pixel[1]) / MAXIMUM_CHANNEL;
                destination[2] = static_cast<float>(pixel[0]) / MAXIMUM_CHANNEL;
                destination[3] = static_cast<float>(pixel[3]) / MAXIMUM_CHANNEL;
            }
            row += pitch;
        }
    } else if (destination_bytes == nullptr) {
        return false;
    }
    if (target != PixelFormat::rgba32_float) {
        output->reset();
        return false;
    }
    store_description(output, target, width, height, width << 4);
    return true;
}

bool Source::convert_from_bgra(PixelFormat target) const {
    switch (target) {
        case PixelFormat::luminance8:
        case PixelFormat::r8:
            extract_channel(BLUE_CHANNEL, width, height, data, pitch, target, output);
            return true;
        case PixelFormat::luminance8_alpha8:
            extract_two_channels(BLUE_CHANNEL, 3, width, height, data, pitch, target, output);
            return true;
        case PixelFormat::rg8:
            extract_two_channels(BLUE_CHANNEL, GREEN_CHANNEL, width, height, data, pitch, target, output);
            return true;
        case PixelFormat::bgr5x1:
        case PixelFormat::bgr5a1:
            reduce_color_format(true, width, height, data, pitch, target, output);
            return true;
        case PixelFormat::rgbx8:
        case PixelFormat::rgba8:
            swap_red_and_blue_channels(width, height, data, pitch, target, output);
            return true;
        case PixelFormat::bgra8:
            return share_data(target);
        case PixelFormat::dxt1:
        case PixelFormat::dxt3:
        case PixelFormat::dxt5:
        case PixelFormat::bc4:
        case PixelFormat::bc5:
            return compress_blocks(true, target);
        default:
            return convert_to_float(target);
    }
}

bool Source::convert_supported(PixelFormat source_format, PixelFormat target) const {
    switch (source_format) {
        case PixelFormat::luminance8:
        case PixelFormat::r8:
            return (target == PixelFormat::r8 || target == PixelFormat::luminance8) && share_data(target);
        case PixelFormat::luminance8_alpha8:
        case PixelFormat::rg8:
            return (target == PixelFormat::rg8 || target == PixelFormat::luminance8_alpha8) && share_data(target);
        case PixelFormat::luminance16:
        case PixelFormat::r16:
            return (target == PixelFormat::r16 || target == PixelFormat::luminance16) && share_data(target);
        case PixelFormat::bgr5x1:
        case PixelFormat::bgr5a1:
            return (target == PixelFormat::bgr5x1 || target == PixelFormat::bgr5a1) && share_data(target);
        case PixelFormat::rgbx8:
        case PixelFormat::rgba8:
            return convert_from_rgb(target);
        case PixelFormat::bgra8:
            return convert_from_bgra(target);
        case PixelFormat::r32_float:
            return target == PixelFormat::r32_float && share_data(target);
        case PixelFormat::rgba32_float:
            if (target == PixelFormat::r32_float) {
                extract_float_channel(RED_CHANNEL, width, height, data, pitch, target, output);
                return true;
            }
            return target == PixelFormat::rgba32_float && share_data(target);
        case PixelFormat::dxt1:
        case PixelFormat::dxt1a:
            return (target == PixelFormat::dxt1 || target == PixelFormat::dxt1a) &&
                   share_block_data(target, compute_pitch_width_bytes_for_tc_format(target, width));
        case PixelFormat::dxt3:
            return target == PixelFormat::dxt3 && share_block_data(target, block_row_bytes(width, 16));
        case PixelFormat::dxt5:
            return target == PixelFormat::dxt5 && share_block_data(target, block_row_bytes(width, 16));
        case PixelFormat::bc4:
            return target == PixelFormat::bc4 && share_block_data(target, block_row_bytes(width, 8));
        case PixelFormat::bc5:
            return target == PixelFormat::bc5 && share_block_data(target, block_row_bytes(width, 16));
        default:
            return false;
    }
}

}

void convert_image_formats(PixelFormat source_format, std::int32_t width, std::int32_t height, PixelFormat target_format, std::uint8_t const* source,
                           std::int32_t pitch, std::uint64_t data_size, TextureImage* output, bool parallel) {
    output->reset();
    Source const description = {
        .width = width, .height = height, .data = source, .pitch = pitch, .data_size = data_size, .output = output, .parallel = parallel};
    if (description.convert_supported(source_format, target_format)) {
        return;
    }
    output->reset();
    std::array<char, MESSAGE_CAPACITY> message;
    auto const source_name = pixel_format_name(source_format);
    auto const target_name = pixel_format_name(target_format);
    std::snprintf(message.data(), message.size(), "convertImageFormats: Unsupported src/dst format combination: %s %s (w=%d h=%d)", source_name.c_str(), target_name.c_str(), width, height);
    throw_runtime_exception(message.data());
}

}
