#include "engine/bitmap_conversion.hpp"
#include "engine/color.hpp"
#include "engine/flags.hpp"
#include "engine/log_function.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/text_format.hpp"
#include "engine/texture_load_options.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
namespace {
constexpr std::size_t CHANNEL_COUNT = 4;
constexpr std::size_t OPTION_STRIDE = 3;
constexpr std::int32_t maximum_bitmaps = 5;
enum class ChannelMixFlag : std::uint8_t {
    invert = 0x1,
    normalize = 0x2,
    subtract = 0x4,
    square = 0x8,
};
}
}

template <>
inline constexpr bool is_flag_enum<engine::ChannelMixFlag> = true;

namespace engine {
namespace {
constexpr std::uint8_t maximum_index = 3;
constexpr std::uint32_t maximum_selector = 7;
constexpr float MAXIMUM_CHANNEL = 255.0f;

enum class Selector : std::uint8_t {
    zero = 0,
    one = 1,
    red = 2,
    green = 3,
    blue = 4,
    alpha = 5,
    luminance = 6,
    srgb_luminance = 7,
};

std::uint32_t source_channel(Selector selector, std::uint32_t index, std::int32_t count, std::uint32_t const* words) {
    auto const available = static_cast<std::int32_t>(index) < count;
    switch (selector) {
        case Selector::zero:
            return 0;
        case Selector::one:
            return 0xff;
        case Selector::red:
            return available ? words[index] : 0;
        case Selector::green:
            return available ? words[index] >> 8 : 0;
        case Selector::blue:
            return available ? words[index] >> 16 : 0;
        case Selector::alpha:
            return available ? words[index] >> 24 : 0;
        case Selector::luminance:
            return available ? PackedColor{.channels = words[index]}.luminance(LuminanceMode::average) : 0;
        case Selector::srgb_luminance: {
            if (!available) {
                return 0;
            }
            auto const luminance = PackedColor{.channels = words[index]}.luminance(LuminanceMode::average);
            auto const scaled = BitmapConversion::srgb_to_linear_table()[luminance] * MAXIMUM_CHANNEL;
            return static_cast<std::uint32_t>(std::max(std::min(round_to_integer(scaled), 255), 0));
        }
    }
    return 0;
}

std::uint32_t normalized(std::uint32_t value, std::uint32_t minimum, std::uint32_t maximum, ChannelMixFlag flags) {
    auto const span = maximum - minimum;
    if (span == 0) {
        return !has_flag(flags, ChannelMixFlag::subtract) ? minimum : 0;
    }
    auto const byte = value & 0xff;
    if (byte <= minimum) {
        return 0;
    }
    if (maximum <= byte) {
        return 0xff;
    }
    auto const fraction = static_cast<float>(static_cast<std::int32_t>(byte - minimum)) / static_cast<float>(static_cast<std::int32_t>(span));
    if (fraction <= 0.0f) {
        return 0;
    }
    if (!(fraction < 1.0f)) {
        return 0xff;
    }
    return static_cast<std::uint32_t>(round_to_integer(fraction * MAXIMUM_CHANNEL));
}

std::uint32_t squared(std::uint32_t value) {
    auto const fraction = static_cast<float>(value & 0xff) / MAXIMUM_CHANNEL;
    auto const product = fraction * fraction;
    if (product <= 0.0f) {
        return 0;
    }
    if (!(product < 1.0f)) {
        return 0xff;
    }
    return static_cast<std::uint32_t>(round_to_integer(product * MAXIMUM_CHANNEL));
}
}

std::uint32_t TextureLoadOptions::mix_channels(std::array<std::uint8_t, 8> const& ranges, std::int32_t count, std::uint32_t const* words) const {
    std::array<std::uint8_t, CHANNEL_COUNT> mixed{};
    for (std::size_t channel = 0; channel < CHANNEL_COUNT; ++channel) {
        auto const selector_value = values[channel * OPTION_STRIDE];
        auto const index = values[channel * OPTION_STRIDE + 1];
        auto const flags = static_cast<ChannelMixFlag>(values[channel * OPTION_STRIDE + 2]);
        if (selector_value > maximum_selector) {
            std::string message;
            format_text(message, "Unknown mix mode %d", static_cast<std::int32_t>(selector_value));
            throw_runtime_exception(message.c_str());
        }
        auto value = source_channel(static_cast<Selector>(selector_value), index, count, words);
        if (flags != ChannelMixFlag{}) {
            if (has_flag(flags, ChannelMixFlag::normalize)) {
                if (index <= maximum_index) {
                    value = normalized(value, ranges[index], ranges[index + CHANNEL_COUNT], flags);
                }
            } else if (has_flag(flags, ChannelMixFlag::subtract) && index <= maximum_index) {
                auto const byte = value & 0xff;
                value = byte < ranges[index] ? 0 : byte - ranges[index];
            }
            if (has_flag(flags, ChannelMixFlag::square)) {
                value = squared(value);
            }
            value ^= 0u - static_cast<std::uint32_t>(has_flag(flags, ChannelMixFlag::invert));
        }
        mixed[channel] = static_cast<std::uint8_t>(value);
    }
    return static_cast<std::uint32_t>(mixed[0]) | static_cast<std::uint32_t>(mixed[1]) << 8 | static_cast<std::uint32_t>(mixed[2]) << 16 |
           static_cast<std::uint32_t>(mixed[3]) << 24;
}

void TextureLoadOptions::measure_channel_ranges(std::array<std::uint8_t, 8>& ranges, std::int32_t count, Bitmap* const* bitmaps) const {
    if (count >= maximum_bitmaps) {
        log_leveled(LogLevel::warning, "%s\n", "Internal error: too many bitmaps");
    }
    std::array<bool, CHANNEL_COUNT> used{};
    for (std::size_t channel = 0; channel < CHANNEL_COUNT; ++channel) {
        auto const index = values[channel * OPTION_STRIDE + 1];
        if (has_flag(static_cast<ChannelMixFlag>(values[channel * OPTION_STRIDE + 2]), ChannelMixFlag::normalize | ChannelMixFlag::subtract) &&
            index <= maximum_index) {
            used[index] = true;
        }
    }
    for (std::size_t index = 0; index < CHANNEL_COUNT; ++index) {
        if (!used[index] || static_cast<std::int32_t>(index) >= count || bitmaps[index] == nullptr) {
            continue;
        }
        auto const* bitmap = bitmaps[index];
        auto remaining = static_cast<std::int64_t>(bitmap->size.height) * static_cast<std::int64_t>(bitmap->size.width);
        if (remaining == 0) {
            continue;
        }
        auto const* pixel = bitmap->pixels.get();
        auto minimum = PackedColor{.channels = *pixel}.luminance(LuminanceMode::average);
        auto maximum = minimum;
        for (--remaining; remaining != 0; --remaining) {
            auto const luminance = PackedColor{.channels = *++pixel}.luminance(LuminanceMode::average);
            auto const lowest = minimum & 0xff;
            auto const highest = maximum & 0xff;
            minimum = luminance < lowest ? luminance : lowest;
            maximum = luminance > highest ? luminance : highest;
        }
        ranges[index] = static_cast<std::uint8_t>(minimum);
        ranges[index + CHANNEL_COUNT] = static_cast<std::uint8_t>(maximum);
    }
}
}
