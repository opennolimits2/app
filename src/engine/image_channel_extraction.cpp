#include "engine/texture_creation.hpp"

#include "engine/allege.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace engine {

namespace {

constexpr std::uint32_t CHANNEL_COUNT = 4;
constexpr std::int32_t BYTES_PER_PIXEL = 4;
constexpr std::int32_t REDUCED_PIXEL_BYTES = 2;
constexpr std::int32_t LARGEST_FIVE_BIT_VALUE = 31;

std::int32_t five_bit_value(std::uint8_t channel) {
    auto const scaled = static_cast<float>(channel) * (31.0f / 255.0f);
    auto const rounded = static_cast<std::int32_t>(scaled + 0.5f);
    auto const limited = rounded < LARGEST_FIVE_BIT_VALUE ? rounded : LARGEST_FIVE_BIT_VALUE;
    return limited > 0 ? limited : 0;
}

}

void extract_channel(std::int32_t channel, std::int32_t width, std::int32_t height, std::uint8_t const* source, std::int32_t pitch,
                     PixelFormat target_format, TextureImage* output) {
    ASSERT(static_cast<std::uint32_t>(channel) < CHANNEL_COUNT);
    output->copy_data(static_cast<std::uint64_t>(static_cast<std::int64_t>(height * width)), nullptr);
    output->describe(target_format, width, height, width);
    auto* destination = output->stored_data();
    if (height < 1 || width < 1) {
        return;
    }
    auto row_offset = channel;
    for (std::int32_t row = 0; row < height; ++row) {
        auto pixel_offset = row_offset;
        for (std::int32_t column = 0; column < width; ++column) {
            *destination++ = source[pixel_offset];
            pixel_offset += BYTES_PER_PIXEL;
        }
        row_offset += pitch;
    }
}

void extract_two_channels(std::int32_t first_channel, std::int32_t second_channel, std::int32_t width, std::int32_t height, std::uint8_t const* source,
                          std::int32_t pitch, PixelFormat target_format, TextureImage* output) {
    ASSERT(static_cast<std::uint32_t>(first_channel) < CHANNEL_COUNT);
    ASSERT(static_cast<std::uint32_t>(second_channel) < CHANNEL_COUNT);
    auto const output_pitch = width * 2;
    output->copy_data(static_cast<std::uint64_t>(static_cast<std::int64_t>(output_pitch * height)), nullptr);
    output->describe(target_format, width, height, output_pitch);
    auto* destination = output->stored_data();
    if (height < 1 || width < 1) {
        return;
    }
    auto const* row = source;
    for (std::int32_t y = 0; y < height; ++y) {
        auto const* first = row + first_channel;
        auto const* second = row + second_channel;
        for (std::int32_t x = 0; x < width; ++x) {
            *destination++ = *first;
            *destination++ = *second;
            first += BYTES_PER_PIXEL;
            second += BYTES_PER_PIXEL;
        }
        row += pitch;
    }
}

void extract_float_channel(std::int32_t channel, std::int32_t width, std::int32_t height, std::uint8_t const* source, std::int32_t pitch,
                           PixelFormat target_format, TextureImage* output) {
    ASSERT(static_cast<std::uint32_t>(channel) < CHANNEL_COUNT);
    output->copy_data(static_cast<std::uint64_t>(static_cast<std::int64_t>(height * width)) * sizeof(float), nullptr);
    output->describe(target_format, width, height, width * static_cast<std::int32_t>(sizeof(float)));
    auto* destination = output->stored_data();
    if (height < 1 || width < 1) {
        return;
    }
    auto const* row = source;
    for (std::int32_t y = 0; y < height; ++y) {
        auto const* pixel = row + static_cast<std::size_t>(channel) * sizeof(float);
        for (std::int32_t x = 0; x < width; ++x) {
            std::memcpy(destination, pixel, sizeof(float));
            destination += sizeof(float);
            pixel += 16;
        }
        row += pitch;
    }
}

void reduce_color_format(bool bgra, std::int32_t width, std::int32_t height, std::uint8_t const* source, std::int32_t pitch, PixelFormat target_format,
                         TextureImage* output) {
    auto const output_pitch = width * REDUCED_PIXEL_BYTES;
    output->copy_data(static_cast<std::uint64_t>(static_cast<std::int64_t>(output_pitch * height)), nullptr);
    output->describe(target_format, width, height, output_pitch);
    auto* destination_row = output->stored_data();
    if (height < 1 || width < 1) {
        return;
    }
    auto const* row = source;
    for (std::int32_t y = 0; y < height; ++y) {
        for (std::int32_t x = 0; x < width; ++x) {
            auto const* pixel = row + static_cast<std::ptrdiff_t>(x) * BYTES_PER_PIXEL;
            auto const high_channel = bgra ? pixel[2] : pixel[0];
            auto const low_channel = bgra ? pixel[0] : pixel[2];
            auto const reduced = static_cast<std::uint16_t>(((pixel[3] << 8) & 0x8000) | (five_bit_value(pixel[1]) << 5) | five_bit_value(low_channel) |
                                                            (five_bit_value(high_channel) << 10));
            std::memcpy(destination_row + static_cast<std::ptrdiff_t>(x) * REDUCED_PIXEL_BYTES, &reduced, sizeof(reduced));
        }
        row += pitch;
        destination_row += static_cast<std::ptrdiff_t>(width) * REDUCED_PIXEL_BYTES;
    }
}

void swap_red_and_blue_channels(std::int32_t width, std::int32_t height, std::uint8_t const* source, std::int32_t pitch, PixelFormat target_format,
                                TextureImage* output) {
    auto const output_pitch = width * BYTES_PER_PIXEL;
    output->copy_data(static_cast<std::uint64_t>(static_cast<std::int64_t>(output_pitch * height)), nullptr);
    output->describe(target_format, width, height, output_pitch);
    auto* destination = output->stored_data();
    if (height < 1 || width < 1) {
        return;
    }
    auto const* row = source;
    for (std::int32_t y = 0; y < height; ++y) {
        for (std::int32_t x = 0; x < width; ++x) {
            auto const* pixel = row + static_cast<std::ptrdiff_t>(x) * BYTES_PER_PIXEL;
            auto* target = destination + (y * width + x) * BYTES_PER_PIXEL;
            target[0] = pixel[2];
            target[1] = pixel[1];
            target[2] = pixel[0];
            target[3] = pixel[3];
        }
        row += pitch;
    }
}

}
