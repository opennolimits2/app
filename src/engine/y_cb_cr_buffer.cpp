#include "engine/y_cb_cr_buffer.hpp"

#include "engine/ogg_av_stream.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/renderer.hpp"
#include "engine/y_cb_cr_plane.hpp"

#include <algorithm>
#include <cstdint>

namespace engine {
namespace {
constexpr std::int32_t CHROMA_CENTER = 128;
}

std::int32_t YCbCrBuffer::chroma_start_row(std::int32_t fragment_row) const {
    auto const& luma = planes[0];
    auto const& chroma = planes[1];
    auto const half_height = (luma.height + 1 + (luma.height + 1 < 0 ? 1 : 0)) >> 1;
    if (chroma.height == half_height) {
        return fragment_row * 4;
    }
    return chroma.height == luma.height ? fragment_row * 8 : 0;
}

namespace {
struct RgbaConversion {
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::uint8_t const* luma_data = nullptr;
    std::int32_t luma_stride = 0;
    std::uint8_t const* blue_difference_data = nullptr;
    std::int32_t blue_difference_stride = 0;
    std::uint8_t const* red_difference_data = nullptr;
    std::int32_t red_difference_stride = 0;
    std::uint32_t* first_row = nullptr;
    std::uint32_t* second_row = nullptr;
    std::int32_t pair_stride = 0;

    void convert_rows(std::int32_t chroma_width, std::int32_t begin, std::int32_t end) const;

private:
    static std::uint32_t clamp_channel(std::int32_t value);
    static std::uint32_t convert_pixel(std::int32_t luma, std::int32_t blue_term, std::int32_t green_term, std::int32_t red_term);
};

std::uint32_t RgbaConversion::clamp_channel(std::int32_t value) {
    if (value < 1) {
        return 0;
    }
    if (static_cast<std::uint32_t>(value) > 0x7f7fff) {
        return 0xff;
    }
    return static_cast<std::uint32_t>(value) >> 15;
}

std::uint32_t RgbaConversion::convert_pixel(std::int32_t luma, std::int32_t blue_term, std::int32_t green_term, std::int32_t red_term) {
    auto const base = luma * 38142 + -610272;
    auto const blue = clamp_channel(base + blue_term);
    auto const green = clamp_channel(base - green_term);
    auto const red = clamp_channel(base + red_term);
    return 0xff000000 | (blue << 16) | (green << 8) | red;
}

void RgbaConversion::convert_rows(std::int32_t chroma_width, std::int32_t begin, std::int32_t end) const {
    if (begin >= end || chroma_width == 0) {
        return;
    }
    for (auto row = begin; row < end; ++row) {
        auto const* first_luma = luma_data + static_cast<std::int64_t>(row) * luma_stride * 2;
        auto const* second_luma = first_luma + luma_stride;
        auto const* blue_difference = blue_difference_data + static_cast<std::int64_t>(row) * blue_difference_stride;
        auto const* red_difference = red_difference_data + static_cast<std::int64_t>(row) * red_difference_stride;
        auto const offset =
            static_cast<std::int32_t>(static_cast<std::uint32_t>(pair_stride) * static_cast<std::uint32_t>(row));
        auto* first_output = first_row + offset;
        auto* second_output = second_row + offset;
        for (auto column = chroma_width; column != 0; --column) {
            auto const blue_centered = *blue_difference++ - CHROMA_CENTER;
            auto const red_centered = *red_difference++ - CHROMA_CENTER;
            auto const blue_term = blue_centered * 66126;
            auto const green_term = red_centered * 26640 + blue_centered * 12812;
            auto const red_term = red_centered * 52298;
            first_output[0] = convert_pixel(first_luma[0], blue_term, green_term, red_term);
            first_output[1] = convert_pixel(first_luma[1], blue_term, green_term, red_term);
            second_output[0] = convert_pixel(second_luma[0], blue_term, green_term, red_term);
            second_output[1] = convert_pixel(second_luma[1], blue_term, green_term, red_term);
            first_luma += 2;
            second_luma += 2;
            first_output += 2;
            second_output += 2;
        }
    }
}
}

void YCbCrBuffer::copy_three_planes(bool flip, VideoFrame& frame, std::int32_t luma_start, std::int32_t luma_end, std::int32_t chroma_start,
                                    std::int32_t chroma_end) const {
    planes[0].copy_rows(frame.planes[0], flip, luma_start, luma_end);
    planes[1].copy_rows(frame.planes[1], flip, chroma_start, chroma_end);
    planes[2].copy_rows(frame.planes[2], flip, chroma_start, chroma_end);
}

void YCbCrBuffer::copy_two_planes(bool flip, VideoFrame& frame, std::int32_t luma_start, std::int32_t luma_end, std::int32_t chroma_start,
                                  std::int32_t chroma_end) const {
    planes[0].copy_rows(frame.planes[0], flip, luma_start, luma_end);
    auto const& blue_difference = planes[1];
    auto const& red_difference = planes[2];
    auto const& target = frame.planes[1];
    if (target.width != blue_difference.width || target.height != blue_difference.height || target.width != red_difference.width ||
        target.height != red_difference.height) {
        return;
    }
    auto const width = target.width;
    auto const rows = chroma_end - chroma_start;
    if (rows < 1 || width < 1) {
        return;
    }
    auto const row_bytes = width * 2;
    std::int32_t offset = chroma_start * row_bytes;
    std::int32_t step = 0;
    if (flip) {
        offset = (blue_difference.height + ~chroma_start) * row_bytes;
        step = -row_bytes * 2;
    }
    auto const* blue_row = blue_difference.data + static_cast<std::int64_t>(blue_difference.stride) * chroma_start;
    auto const* red_row = red_difference.data + static_cast<std::int64_t>(red_difference.stride) * chroma_start;
    auto* output = target.data + offset;
    for (auto remaining = rows; remaining > 0; --remaining) {
        for (std::int32_t column = 0; column < width; ++column) {
            *output++ = blue_row[column];
            *output++ = red_row[column];
        }
        output += step;
        blue_row += blue_difference.stride;
        red_row += red_difference.stride;
    }
}

void YCbCrBuffer::convert_to_rgba(bool flip, std::uint32_t* pixels, bool threaded) const {
    auto const& luma = planes[0];
    auto const& blue_difference = planes[1];
    auto const& red_difference = planes[2];
    if (luma.width == 0 || luma.height == 0 || blue_difference.width != (luma.width >> 1) || red_difference.width != blue_difference.width ||
        blue_difference.height != (luma.height >> 1) || red_difference.height != blue_difference.height) {
        return;
    }
    RgbaConversion conversion = {
        .width = luma.width,
        .height = luma.height,
        .luma_data = luma.data,
        .luma_stride = luma.stride,
        .blue_difference_data = blue_difference.data,
        .blue_difference_stride = blue_difference.stride,
        .red_difference_data = red_difference.data,
        .red_difference_stride = red_difference.stride,
    };
    auto const width = static_cast<std::int64_t>(luma.width);
    if (flip) {
        conversion.first_row = pixels + static_cast<std::int32_t>(static_cast<std::uint32_t>(luma.height - 1) * static_cast<std::uint32_t>(luma.width));
        conversion.second_row = conversion.first_row - width;
        conversion.pair_stride = -(luma.width << 1);
    } else {
        conversion.first_row = pixels;
        conversion.second_row = pixels + width;
        conversion.pair_stride = luma.width << 1;
    }
    std::int32_t thread_count = 1;
    if (threaded) {
        auto const area = static_cast<std::int32_t>(static_cast<std::uint32_t>(blue_difference.height) * static_cast<std::uint32_t>(blue_difference.width));
        thread_count = std::max<std::int32_t>(area / static_cast<std::int32_t>(160000), 1);
    }
    auto const chroma_width = blue_difference.width;
    ParallelOptions{.thread_count = thread_count, .priority = parallel_priority()}.parallel_for(0, blue_difference.height,
                                                                                   [&conversion, chroma_width](std::int32_t begin, std::int32_t end) { conversion.convert_rows(chroma_width, begin, end); });
}
}
