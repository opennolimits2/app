#include "engine/bitmap.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/bitmap_conversion.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/color.hpp"
#include "engine/graph_tools_bitmap.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/texture_creation.hpp"
#include "engine/vector.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace engine {

std::uint32_t Bitmap::gray_with_alpha(std::uint32_t luminance, std::uint32_t color) {
    auto value = luminance << 16;
    value = (value & 0x00ffffffu) | ((color >> 24) << 24);
    value = (value & 0xffff00ffu) | ((luminance & 0xffu) << 8);
    return value | luminance;
}

void Bitmap::set_pixels(BitmapSize const& new_size, std::unique_ptr<std::uint32_t[]> new_pixels) {
    if (!new_size.storable()) {
        throw_runtime_exception("Invalid bitmap size");
    }
    pixels = std::move(new_pixels);
    size = new_size;
}

Bitmap::Bitmap() = default;

Bitmap::~Bitmap() = default;

IntrusivePointer<Bitmap> create_bitmap() {
    return IntrusivePointer<Bitmap>{new Bitmap()};
}

void Bitmap::clear() {
    auto const empty = BitmapSize{};
    set_pixels(empty, empty.allocate_pixels());
    loaded_from_jpeg = false;
}

void Bitmap::set_size(BitmapSize const& new_size) {
    if (new_size.width == size.width && new_size.height == size.height) {
        return;
    }
    auto const empty = BitmapSize{};
    set_pixels(empty, empty.allocate_pixels());
    set_pixels(new_size, new_size.allocate_pixels());
}

void Bitmap::assign(Bitmap const& source) {
    if (&source == this) {
        return;
    }
    auto const source_size = source.size;
    set_size(source_size);
    auto const pixel_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(source_size.height) * static_cast<std::uint32_t>(source_size.width));
    std::copy_n(source.pixels.get(), pixel_count, pixels.get());
    if (source.palette == nullptr) {
        palette.reset();
        return;
    }
    palette = std::make_unique<BitmapPalette>(*source.palette);
}

bool Bitmap::reduce_to_single_color() {
    auto const count = static_cast<std::int32_t>(static_cast<std::uint32_t>(size.width) * static_cast<std::uint32_t>(size.height));
    if (count < 2) {
        return false;
    }
    auto const color = pixels[0];
    if (pixels[1] != color) {
        return false;
    }
    for (std::uint64_t index = 2; index != static_cast<std::uint32_t>(count); ++index) {
        if (pixels[index] != color) {
            return false;
        }
    }
    set_size(BitmapSize{.width = 1, .height = 1});
    pixels[0] = color;
    return true;
}

void Bitmap::flip_vertical() {
    auto const width = size.width;
    auto const height = size.height;
    if (height < 2 || width < 1) {
        return;
    }
    auto const half_height = static_cast<std::uint32_t>(height) >> 1;
    for (std::uint32_t row = 0; row < half_height; ++row) {
        auto* upper = pixels.get() + static_cast<std::int64_t>(width) * row;
        auto* lower = pixels.get() + static_cast<std::int64_t>(width * (height - 1 - static_cast<std::int32_t>(row)));
        for (std::int32_t column = 0; column < width; ++column) {
            std::swap(upper[column], lower[column]);
        }
    }
}

void Bitmap::flip_horizontal() {
    auto const width = size.width;
    auto const height = size.height;
    if (height < 1 || width < 2) {
        return;
    }
    auto const half_width = static_cast<std::uint32_t>(width) >> 1;
    for (std::int32_t row = 0; row < height; ++row) {
        auto* line = pixels.get() + static_cast<std::int64_t>(width) * row;
        auto mirrored = width - 1;
        for (std::uint32_t column = 0; column < half_width; ++column) {
            std::swap(line[column], line[mirrored]);
            mirrored = mirrored - 1;
        }
    }
}

void Bitmap::fill(std::uint32_t color) {
    auto const count = static_cast<std::uint64_t>(static_cast<std::int64_t>(size.width) * static_cast<std::int64_t>(size.height));
    for (std::uint64_t index = 0; index != count; ++index) {
        pixels[index] = color;
    }
}

void Bitmap::set_alpha(std::int32_t alpha) {
    auto const count = static_cast<std::uint64_t>(static_cast<std::int64_t>(size.width) * static_cast<std::int64_t>(size.height));
    auto clamped = alpha < 0xff ? alpha : 0xff;
    clamped = clamped > 0 ? clamped : 0;
    for (std::uint64_t index = 0; index != count; ++index) {
        PackedColor pixel{.channels = pixels[index]};
        pixel.set_alpha(static_cast<std::uint8_t>(clamped));
        pixels[index] = pixel.channels;
    }
}

void Bitmap::apply_tone_curve(float gamma, ToneCurve type, float scale, float offset) {
    auto const count = static_cast<std::uint64_t>(static_cast<std::int64_t>(size.width) * static_cast<std::int64_t>(size.height));
    if (count == 0) {
        return;
    }
    auto const exponent = std::max(gamma, 0.0f);
    if (type == ToneCurve::gamma && scale == -1.0f && exponent == 1.0f && offset == 1.0f) {
        type = ToneCurve::inverted;
    }
    std::array<std::uint8_t, 256> curve{};
    for (std::size_t level = 0; level != curve.size(); ++level) {
        if (type == ToneCurve::linear_inverted) {
            curve[level] = BitmapConversion::linear_to_srgb_byte(1.0f - BitmapConversion::srgb_to_linear_table()[level]);
        } else if (type == ToneCurve::gamma) {
            auto const mapped = std::clamp(offset + std::pow(static_cast<float>(level) / 255.0f, exponent) * scale, 0.0f, 1.0f);
            curve[level] = static_cast<std::uint8_t>(static_cast<std::int32_t>(mapped * 255.0f + 0.5f));
        } else {
            curve[level] = static_cast<std::uint8_t>(255 - level);
        }
    }
    for (std::uint64_t index = 0; index != count; ++index) {
        PackedColor pixel{.channels = pixels[index]};
        pixel.set_red(curve[pixel.red()]);
        pixel.set_green(curve[pixel.green()]);
        pixel.set_blue(curve[pixel.blue()]);
        pixels[index] = pixel.channels;
    }
}

AlphaType Bitmap::alpha_type() const {
    return GraphTools::alpha_type(size.width, size.height, pixels.get(), size.width);
}

void Bitmap::copy_rectangle(std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height, std::int32_t destination_x,
                            std::int32_t destination_y, std::int32_t destination_pitch, std::int32_t, std::uint32_t* destination) const {
    if (height < 1 || width < 1) {
        return;
    }
    auto const end_row = height + y;
    auto const end_column = static_cast<std::int64_t>(width + x);
    auto destination_index = destination_pitch * destination_y + destination_x;
    auto row = y;
    do {
        auto const* source = pixels.get() + static_cast<std::int64_t>(size.width * row);
        auto target = destination_index;
        auto column = static_cast<std::int64_t>(x);
        do {
            destination[static_cast<std::int64_t>(target)] = source[column];
            column = column + 1;
            target = target + 1;
        } while (column < end_column);
        row = row + 1;
        destination_index = destination_index + destination_pitch;
    } while (row < end_row);
}

void Bitmap::set_saturation(float saturation) {
    if (!(saturation < 1.0f) || pixels == nullptr) {
        return;
    }
    auto count = static_cast<std::uint32_t>(size.height) * static_cast<std::uint32_t>(size.width);
    if (count == 0) {
        return;
    }
    auto const factor = std::fmax(saturation, 0.0f);
    auto* pixel = pixels.get();
    if (factor == 0.0f) {
        do {
            PackedColor const color{.channels = *pixel};
            *pixel = gray_with_alpha(color.luminance(LuminanceMode::rec601_linear), color.channels);
            ++pixel;
            --count;
        } while (count != 0);
        return;
    }
    do {
        auto const original = *pixel;
        PackedColor const color{.channels = original};
        auto const gray = gray_with_alpha(color.luminance(LuminanceMode::rec601_linear), original);
        PackedColor blended;
        blended.set_interpolated(gray, original, factor, true);
        *pixel = blended.channels;
        ++pixel;
        --count;
    } while (count != 0);
}

void Bitmap::resize(BitmapSize const& new_size, bool srgb, bool parallel) {
    if (new_size.width < 1 || new_size.height < 1 || size.width < 1 || size.height < 1) {
        return;
    }
    auto scaled = new_size.allocate_pixels();
    GraphTools::scale_image(static_cast<std::uint32_t>(size.width), static_cast<std::uint32_t>(size.height), size.width, pixels.get(),
                            static_cast<std::uint32_t>(new_size.width), static_cast<std::uint32_t>(new_size.height), new_size.width, scaled.get(), false, srgb,
                            parallel);
    set_pixels(new_size, std::move(scaled));
}

void Bitmap::resize_canvas(BitmapSize const& new_size, std::uint32_t color, std::int32_t offset_x, std::int32_t offset_y) {
    if (new_size.width < 1 || new_size.height < 1) {
        return;
    }
    if (new_size.width == size.width && new_size.height == size.height) {
        return;
    }
    auto const* const source = pixels.get();
    auto resized = new_size.allocate_pixels();
    auto* destination = resized.get();
    for (std::int64_t row = 0; row < new_size.height; ++row) {
        auto const source_row = row - offset_y;
        for (std::int64_t column = 0; column < new_size.width; ++column) {
            auto const source_column = column - offset_x;
            auto const inside = source_row >= 0 && source_row < size.height && source_column >= 0 && source_column < size.width;
            *destination++ = inside ? source[source_row * size.width + source_column] : color;
        }
    }
    set_pixels(new_size, std::move(resized));
}

void Bitmap::scale_into(BitmapSize const& new_size, bool srgb, bool parallel, std::uint32_t* destination) const {
    if (new_size.width < 1 || new_size.height < 1 || size.width < 1 || size.height < 1) {
        return;
    }
    GraphTools::scale_image(static_cast<std::uint32_t>(size.width), static_cast<std::uint32_t>(size.height), size.width, pixels.get(),
                            static_cast<std::uint32_t>(new_size.width), static_cast<std::uint32_t>(new_size.height), new_size.width, destination, false,
                            srgb, parallel);
}

void Bitmap::fix_zero_alpha(bool alpha_tested, bool linear) {
    auto const copied_size = size;
    engine::fix_zero_alpha(alpha_tested, linear, &copied_size, size.width, pixels.get());
}

namespace {
std::int32_t wrapped_float_index(std::int32_t pixel_index) {
    return pixel_index * 4;
}

void clear_pixel(float* destination, std::int32_t float_index) {
    auto* const output = destination + float_index;
    output[0] = 0.0f;
    output[1] = 0.0f;
    output[2] = 0.0f;
    output[3] = 0.0f;
}

void convolve(float const* source, float* destination, float const* kernel, std::int32_t kernel_size, std::int32_t first_index,
              std::int32_t extent, std::int32_t source_base, std::int32_t source_step, std::int32_t destination_index) {
    std::array<double, 4> sums = {0.0, 0.0, 0.0, 0.0};
    auto index = first_index;
    for (std::int64_t tap = 0; tap != kernel_size; ++tap) {
        auto const upper = index < extent ? index : extent - 1;
        auto const clamped = index < 0 ? 0 : upper;
        auto const pixel_index = wrapped_sum(wrapped_product(clamped, source_step), source_base);
        auto const* const pixel = source + wrapped_float_index(pixel_index);
        auto const weight = kernel[tap];
        for (std::size_t channel = 0; channel < 4; ++channel) {
            auto const product = weight * pixel[channel];
            sums[channel] = sums[channel] + static_cast<double>(product);
        }
        index = wrapped_sum(index, 1);
    }
    auto* const output = destination + wrapped_float_index(destination_index);
    output[0] = static_cast<float>(sums[0]);
    output[1] = static_cast<float>(sums[1]);
    output[2] = static_cast<float>(sums[2]);
    output[3] = static_cast<float>(sums[3]);
}

struct HorizontalBlurTask {
    std::int32_t width = 0;
    std::int32_t kernel_size = 0;
    float const* kernel = nullptr;
    std::int32_t half_kernel = 0;
    float const* source = nullptr;
    float* destination = nullptr;

    void operator()(std::int32_t first_row, std::int32_t end_row) const {
        if (first_row >= end_row) {
            return;
        }
        if (width < 1) {
            return;
        }
        if (kernel_size <= 0) {
            for (std::int32_t row = first_row; row != end_row; ++row) {
                auto offset = wrapped_float_index(wrapped_product(width, row));
                for (std::int64_t column = 0; column != width; ++column) {
                    clear_pixel(destination, offset);
                    offset = wrapped_sum(offset, 4);
                }
            }
            return;
        }
        for (std::int32_t row = first_row; row != end_row; ++row) {
            auto const row_offset = wrapped_product(row, width);
            auto first_index = wrapped_sum(0, -half_kernel);
            for (std::int64_t column = 0; column != width; ++column) {
                convolve(source, destination, kernel, kernel_size, first_index, width, row_offset, 1,
                         wrapped_sum(static_cast<std::int32_t>(column), row_offset));
                first_index = wrapped_sum(first_index, 1);
            }
        }
    }
};

struct VerticalBlurTask {
    std::int32_t height = 0;
    std::int32_t width = 0;
    std::int32_t kernel_size = 0;
    float const* kernel = nullptr;
    std::int32_t half_kernel = 0;
    float const* source = nullptr;
    float* destination = nullptr;

    void operator()(std::int32_t first_column, std::int32_t end_column) const {
        if (first_column >= end_column) {
            return;
        }
        if (height < 1) {
            return;
        }
        if (kernel_size <= 0) {
            for (std::int32_t column = first_column; column != end_column; ++column) {
                auto offset = wrapped_float_index(column);
                for (std::int64_t row = 0; row != height; ++row) {
                    clear_pixel(destination, offset);
                    offset = wrapped_sum(offset, wrapped_float_index(width));
                }
            }
            return;
        }
        for (std::int32_t column = first_column; column != end_column; ++column) {
            auto first_index = wrapped_sum(0, -half_kernel);
            for (std::int64_t row = 0; row != height; ++row) {
                convolve(source, destination, kernel, kernel_size, first_index, height, column, width,
                         wrapped_sum(wrapped_product(static_cast<std::int32_t>(row), width), column));
                first_index = wrapped_sum(first_index, 1);
            }
        }
    }
};
}

void Bitmap::gaussian_kernel(std::int32_t size, float* kernel) {
    ASSERT((size & 1) != 0);
    auto const remaining = size - 1;
    if (remaining < 0) {
        return;
    }
    if (remaining == 0) {
        kernel[0] = 1.0f;
        return;
    }
    auto const center = static_cast<double>(static_cast<std::int32_t>(static_cast<std::uint32_t>(remaining) >> 1));
    auto const sigma = center / 3.0;
    auto const scaled_sigma = sigma * 0x1.3bd3cc9be45dep5;
    auto const amplitude = 1.0 / scaled_sigma;
    auto const variance = sigma * sigma;
    auto const two_variance = variance + variance;
    auto const count = static_cast<std::uint32_t>(size);
    auto* const weights = static_cast<double*>(allocate_aligned_memory(static_cast<std::size_t>(count) * sizeof(double)));
    double sum = 0.0;
    for (std::uint32_t index = 0; index != count; ++index) {
        auto const offset = static_cast<double>(static_cast<std::int32_t>(index)) - center;
        auto const negated = -offset;
        auto const squared = offset * negated;
        auto const exponent = squared / two_variance;
        auto const weight = amplitude * std::exp(exponent);
        weights[index] = weight;
        sum = sum + weight;
    }
    for (std::uint32_t index = 0; index != count; ++index) {
        kernel[index] = static_cast<float>(weights[index] / sum);
    }
    free_aligned_memory(weights);
}

void Bitmap::blur(std::int32_t kernel_size, float const* kernel, std::int32_t pass_count) {
    auto const last_tap = kernel_size - 1;
    if (last_tap < 0) {
        return;
    }
    if ((kernel_size & 1) == 0) {
        return;
    }
    auto const width = size.width;
    auto const height = size.height;
    if (width < 1 || height < 1) {
        return;
    }
    auto const pixel_count = wrapped_product(width, height);
    std::vector<float> scratch(static_cast<std::size_t>(static_cast<std::int64_t>(wrapped_product(pixel_count, 8))));
    auto* const first = scratch.data();
    auto* const second = first + wrapped_float_index(pixel_count);
    if (pixel_count >= 1) {
        auto const& linear_table = BitmapConversion::srgb_to_linear_table();
        auto const* source_pixel = pixels.get();
        auto* output = first;
        for (std::int64_t index = 0; index != pixel_count; ++index) {
            auto const packed = *source_pixel++;
            output[0] = linear_table[packed & 0xff];
            output[1] = linear_table[(packed >> 8) & 0xff];
            output[2] = linear_table[(packed >> 16) & 0xff];
            output[3] = static_cast<float>(packed >> 24) * 0.003921569f;
            output += 4;
        }
    }
    ParallelOptions const options = {.thread_count = AUTOMATIC_THREAD_COUNT, .priority = parallel_priority()};
    auto const half_kernel = static_cast<std::int32_t>(static_cast<std::uint32_t>(last_tap) >> 1);
    for (auto pass = pass_count; pass >= 1; --pass) {
        {
            ParallelRangeBody const horizontal = HorizontalBlurTask{.width = width,
                                                                    .kernel_size = kernel_size,
                                                                    .kernel = kernel,
                                                                    .half_kernel = half_kernel,
                                                                    .source = first,
                                                                    .destination = second};
            options.parallel_for(0, height, horizontal);
        }
        {
            ParallelRangeBody const vertical = VerticalBlurTask{.height = height,
                                                                .width = width,
                                                                .kernel_size = kernel_size,
                                                                .kernel = kernel,
                                                                .half_kernel = half_kernel,
                                                                .source = second,
                                                                .destination = first};
            options.parallel_for(0, width, vertical);
        }
    }
    auto const final_width = size.width;
    auto const final_height = size.height;
    if (final_width < 1 || final_height < 1) {
        return;
    }
    auto const final_count = wrapped_product(final_height, final_width);
    if (final_count < 1) {
        return;
    }
    auto const* color = first;
    for (std::int64_t index = 0; index != final_count; ++index) {
        PackedColor pixel{.channels = pixels[index]};
        pixel.set_from_linear_rgba({.x = color[0], .y = color[1], .z = color[2], .w = color[3]});
        pixels[index] = pixel.channels;
        color += 4;
    }
}

void Bitmap::copy_pixels(std::uint32_t const* source, std::int32_t width, std::int32_t height) {
    pixels.reset();
    size = {};
    if (width < 1 || height < 1) {
        return;
    }
    auto const count = static_cast<std::size_t>(static_cast<std::int64_t>(width * height));
    pixels = std::make_unique_for_overwrite<std::uint32_t[]>(count);
    size = {.width = width, .height = height};
    std::copy_n(source, count, pixels.get());
}

namespace {
constexpr float BYTE_SCALE = 127.0f;

constexpr std::int32_t MAXIMUM_SIGNED_CHANNEL = 127;

constexpr std::int32_t MINIMUM_SIGNED_CHANNEL = -127;

constexpr std::int32_t SIGN_BIT_FLIP = 0x80;

std::int32_t channel_sum(std::uint32_t pixel) {
    return static_cast<std::int32_t>(pixel & 0xffU) + static_cast<std::int32_t>((pixel >> 8) & 0xffU) +
           static_cast<std::int32_t>((pixel >> 16) & 0xffU);
}

float gray(std::uint32_t pixel) {
    return static_cast<float>(static_cast<double>(channel_sum(pixel)) / 765.0);
}

std::int32_t rounded(float value) {
    return static_cast<std::int32_t>(value + (value >= 0.0f ? 0.5f : -0.49999988f));
}

std::uint8_t signed_channel_byte(float value) {
    auto channel = rounded(value);
    channel = channel < MAXIMUM_SIGNED_CHANNEL ? channel : MAXIMUM_SIGNED_CHANNEL;
    channel = channel > MINIMUM_SIGNED_CHANNEL ? channel : MINIMUM_SIGNED_CHANNEL;
    return static_cast<std::uint8_t>(channel ^ SIGN_BIT_FLIP);
}

struct HeightToNormalsTask {
    std::int32_t width = 0;
    std::int32_t height = 0;
    bool sobel_filter = false;
    bool wrap_edges = false;
    std::uint32_t const* source = nullptr;
    std::uint32_t* destination = nullptr;
    float strength = 0;
    bool height_in_alpha = false;

    void convert_rows(std::int32_t first_row, std::int32_t end_row) const {
        if (first_row >= end_row) {
            return;
        }
        if (width < 1) {
            return;
        }
        for (auto row = first_row; row != end_row; ++row) {
            auto const row_start = row * width;
            auto const down_row = row + 1 < height ? row + 1 : (wrap_edges ? 0 : row);
            auto const up_row = row < 1 ? (wrap_edges ? height - 1 : row) : row - 1;
            for (std::int32_t column = 0; column < width; ++column) {
                auto const right_column = column + 1 < width ? column + 1 : (wrap_edges ? 0 : column);
                auto const left_column = column == 0 ? (wrap_edges ? width - 1 : 0) : column - 1;
                auto const right = gray(source[right_column + row_start]);
                auto const left = gray(source[left_column + row_start]);
                auto const down_start = down_row * width;
                auto const down = gray(source[static_cast<std::int64_t>(column) + down_start]);
                auto const up_start = up_row * width;
                auto const up = gray(source[static_cast<std::int64_t>(column) + up_start]);
                float dx = 0;
                float dy = 0;
                if (sobel_filter) {
                    auto const top_left = gray(source[up_start + left_column]);
                    auto const bottom_left = gray(source[down_start + left_column]);
                    auto const bottom_right = gray(source[down_start + right_column]);
                    auto const top_right = gray(source[up_start + right_column]);
                    auto const quarter = strength * 0.25f;
                    auto const horizontal = left - right;
                    dx = quarter * (horizontal * 2.0f + (bottom_left - bottom_right) + top_left - top_right);
                    auto const vertical = up - down;
                    dy = quarter * (vertical * 2.0f + (top_left - bottom_left) + top_right - bottom_right);
                } else {
                    dx = (left - right) * strength;
                    dy = (up - down) * strength;
                }
                auto const length = std::sqrt(dx * dx + dy * dy + 1.0f);
                float normal_x = 0;
                float normal_y = 0;
                float normal_z = 0;
                if (!(length < 0x1p-22f)) {
                    auto const inverse = 1.0f / length;
                    normal_x = dx * inverse;
                    normal_y = dy * inverse;
                    normal_z = inverse;
                }
                PackedColor pixel;
                pixel.set_red(signed_channel_byte(normal_x * BYTE_SCALE));
                pixel.set_green(signed_channel_byte(normal_y * BYTE_SCALE));
                pixel.set_blue(signed_channel_byte(normal_z * BYTE_SCALE));
                if (!height_in_alpha) {
                    pixel.set_alpha(static_cast<std::uint8_t>(source[row_start + column] >> 24));
                } else {
                    auto const average = static_cast<float>(channel_sum(source[static_cast<std::int64_t>(width) * row + column])) / 3.0f;
                    auto alpha = rounded(average);
                    alpha = alpha < 0xff ? alpha : 0xff;
                    alpha = alpha > 0 ? alpha : 0;
                    pixel.set_alpha(static_cast<std::uint8_t>(alpha));
                }
                destination[row_start + column] = pixel.channels;
            }
        }
    }
};
}

void Bitmap::convert_height_to_normals(float scale, bool sobel_filter, bool wrap_edges, bool height_in_alpha, std::int32_t parallel) {
    auto const width = size.width;
    auto const height = size.height;
    auto* const source = pixels.get();
    auto const new_size = BitmapSize{.width = width, .height = height};
    auto destination = new_size.allocate_pixels();
    auto const thread_count = parallel == 0 ? SERIAL_THREAD_COUNT : AUTOMATIC_THREAD_COUNT;
    ParallelOptions const options = {.thread_count = thread_count, .priority = parallel_priority()};
    auto const dispatches_with_priority = default_dispatches_with_priority;
    HeightToNormalsTask const task = {.width = width,
                                      .height = height,
                                      .sobel_filter = sobel_filter,
                                      .wrap_edges = wrap_edges,
                                      .source = source,
                                      .destination = destination.get(),
                                      .strength = scale * 0.5f,
                                      .height_in_alpha = height_in_alpha};
    ParallelRangeBody const body = [task](std::int32_t first_row, std::int32_t end_row) { task.convert_rows(first_row, end_row); };
    if (dispatches_with_priority) {
        auto const chunk = static_cast<std::int32_t>(std::ceil(static_cast<float>(height) / (static_cast<float>(thread_count) * 4.2f)));
        options.parallel_for_chunked(0, height, chunk, body);
    } else {
        options.parallel_for(0, height, body);
    }
    set_pixels(new_size, std::move(destination));
}
}
