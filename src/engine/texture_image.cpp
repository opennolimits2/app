#include "engine/texture_image.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/shared_resource.hpp"
#include "engine/texture_creation.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>

namespace engine {
namespace {
constexpr std::int32_t BLUR_KERNEL_SIZE = 3;

constexpr std::array<float, 9> BLUR_KERNEL = {1.0f, 2.0f, 1.0f, 2.0f, 4.0f, 2.0f, 1.0f, 2.0f, 1.0f};

struct KernelFilterTask {
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::int32_t kernel_size = 0;
    std::int32_t kernel_half = 0;
    float const* kernel = nullptr;
    std::uint8_t const* source = nullptr;
    std::uint8_t* destination = nullptr;
    std::int32_t destination_pitch = 0;
    std::uint8_t* unused_destination = nullptr;
    std::int32_t source_pitch = 0;

    void filter_rows(std::int32_t first, std::int32_t last) const;
};

void KernelFilterTask::filter_rows(std::int32_t first, std::int32_t last) const {
    for (auto row = first; row < last; ++row) {
        if (width < 1) {
            continue;
        }
        for (std::int32_t column = 0; column < width; ++column) {
            for (std::int32_t channel = 0; channel < 4; ++channel) {
                auto const source_index = source_pitch * row + (channel + column * 4);
                auto const destination_index = destination_pitch * row + (channel + column * 4);
                if (kernel_size <= 0) {
                    destination[destination_index] = source[source_index];
                    continue;
                }
                auto sum = 0.0f;
                auto accumulated = 0.0f;
                auto const* weights = kernel;
                auto row_start = source_pitch * (row - kernel_half) + (column * 4 + channel) - kernel_half * 4;
                for (std::int64_t kernel_row = 0; kernel_row < kernel_size; ++kernel_row) {
                    auto const source_row = static_cast<std::int32_t>(row - kernel_half + kernel_row);
                    if (source_row >= 0 && source_row < height) {
                        auto source_column = column - kernel_half;
                        auto sample_index = row_start;
                        auto const* weight = weights;
                        for (std::int64_t kernel_column = 0; kernel_column < kernel_size; ++kernel_column) {
                            if (source_column >= 0 && source_column < width) {
                                auto const value = *weight;
                                sum = sum + value;
                                accumulated = value * static_cast<float>(source[sample_index]) + accumulated;
                            }
                            ++weight;
                            sample_index += 4;
                            ++source_column;
                        }
                    }
                    weights += kernel_size;
                    row_start += source_pitch;
                }
                if (sum < 0x1p-22f) {
                    destination[destination_index] = source[source_index];
                    continue;
                }
                auto const average = accumulated / sum;
                auto const biased = average + (average < 0.0f ? -0.49999988f : 0.5f);
                auto result = static_cast<std::int32_t>(biased);
                result = result < 255 ? result : 255;
                result = result > 0 ? result : 0;
                destination[destination_index] = static_cast<std::uint8_t>(result);
            }
        }
    }
}

void filter_with_kernel(std::int32_t kernel_size, float const* kernel, std::int32_t width, std::int32_t height, std::int32_t source_pitch,
                        std::uint8_t const* source, std::int32_t destination_pitch, std::uint8_t* destination) {
    KernelFilterTask const task = {
        .width = width,
        .height = height,
        .kernel_size = kernel_size,
        .kernel_half = kernel_size / 2,
        .kernel = kernel,
        .source = source,
        .destination = destination,
        .destination_pitch = destination_pitch,
        .unused_destination = destination,
        .source_pitch = source_pitch,
    };
    ParallelOptions const options = {.thread_count = AUTOMATIC_THREAD_COUNT, .priority = parallel_priority()};
    options.parallel_for(0, height, [task](std::int32_t first, std::int32_t last) { task.filter_rows(first, last); });
}
}

void TextureImage::blur_image() {
    if (pitch < 1) {
        return;
    }
    auto const width = size.width;
    auto const height = size.height;
    if (width < 1 || height < 1) {
        return;
    }
    auto* const pixels = stored_data();
    auto const byte_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(height) * static_cast<std::uint32_t>(pitch));
    auto* const scratch = byte_count < 4 ? nullptr
                                         : static_cast<std::uint8_t*>(allocate_aligned_memory(
                                               static_cast<std::size_t>(static_cast<std::int64_t>(byte_count & ~3))));
    for (std::int32_t pair = 0; pair < 5; ++pair) {
        filter_with_kernel(BLUR_KERNEL_SIZE, BLUR_KERNEL.data(), width, height, pitch, pixels, pitch, scratch);
        filter_with_kernel(BLUR_KERNEL_SIZE, BLUR_KERNEL.data(), width, height, pitch, scratch, pitch, pixels);
    }
    if (scratch != nullptr) {
        free_aligned_memory(scratch);
    }
}

void TextureImage::reset() {
    data_size = 0;
    referenced_data = nullptr;
    size = {};
    pitch = 0;
    format = PixelFormat::none;
    storage = {};
}

void TextureImage::copy_data(std::uint64_t new_data_size, std::uint8_t const* source) {
    referenced_data = nullptr;
    storage.resize(new_data_size);
    data_size = new_data_size;
    if (new_data_size != 0 && source != nullptr) {
        std::memcpy(storage.data(), source, new_data_size);
    }
}

void TextureImage::reference_data(std::uint64_t new_data_size, std::uint8_t const* source) {
    storage = {};
    referenced_data = source;
    data_size = new_data_size;
}

void TextureImage::fill_image_border(bool fills_color, bool fills_alpha) {
    auto const width = size.width;
    auto const height = size.height;
    if (width < 1 || height < 1) {
        return;
    }
    auto const clear_pixel = [fills_color, fills_alpha](std::uint8_t* pixel) {
        if (fills_color) {
            pixel[0] = 0;
            pixel[1] = 0;
            pixel[2] = 0;
        }
        if (fills_alpha) {
            pixel[3] = 0;
        }
    };
    auto* const pixels = stored_data();
    auto const right_offset = static_cast<std::int64_t>(width * 4 - 4);
    auto* row = pixels;
    for (auto remaining = static_cast<std::int64_t>(height); remaining != 0; --remaining) {
        clear_pixel(row);
        clear_pixel(row + right_offset);
        row += static_cast<std::int64_t>(pitch);
    }
    if (width < 3) {
        return;
    }
    auto* const bottom = pixels + (static_cast<std::int64_t>(height) - 1) * static_cast<std::int64_t>(pitch);
    for (std::int64_t column = 1; column != width - 1; ++column) {
        clear_pixel(pixels + column * 4);
        clear_pixel(bottom + column * 4);
    }
}
}
