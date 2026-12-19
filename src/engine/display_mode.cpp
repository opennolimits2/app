#include "engine/display_mode.hpp"

#include "engine/text_format.hpp"

#include <algorithm>
#include <cstdint>
#include <string>

namespace engine {

namespace {

float refresh_rate(DisplayMode const& mode) {
    auto const denominator = mode.refresh_rate_denominator;
    if (denominator == 0) {
        return 0;
    }
    if (denominator == 1) {
        return static_cast<float>(mode.refresh_rate_numerator);
    }
    return static_cast<float>(mode.refresh_rate_numerator) / static_cast<float>(denominator);
}

}

bool DisplayModeLess::operator()(DisplayMode const& left, DisplayMode const& right) const {
    if (left.bits_per_pixel != right.bits_per_pixel) {
        return left.bits_per_pixel < right.bits_per_pixel;
    }
    if (left.width != right.width) {
        return static_cast<std::int32_t>(left.width) < static_cast<std::int32_t>(right.width);
    }
    if (left.height != right.height) {
        return static_cast<std::int32_t>(left.height) < static_cast<std::int32_t>(right.height);
    }
    auto const left_rate = refresh_rate(left);
    auto const right_rate = refresh_rate(right);
    if (left_rate < right_rate) {
        return true;
    }
    if (left_rate != right_rate) {
        return false;
    }
    return left.flags < right.flags;
}

std::int32_t display_mode_refresh_rate(DisplayMode const& mode) {
    if (mode.refresh_rate_denominator == 1) {
        return static_cast<std::int32_t>(mode.refresh_rate_numerator);
    }
    auto const rate = refresh_rate(mode);
    auto const rounding = !(rate >= 0.0f) ? -0.49999988f : 0.5f;
    return static_cast<std::int32_t>(rate + rounding);
}

std::string display_mode_text(DisplayMode const& mode) {
    std::string text;
    auto const numerator = mode.refresh_rate_numerator;
    auto const denominator = mode.refresh_rate_denominator;
    if (numerator == 0 || denominator == 0) {
        format_text(text, "%dx%dx%d at default refresh rate", mode.width, mode.height, mode.bits_per_pixel);
        return text;
    }
    if (denominator == 1) {
        format_text(text, "%dx%dx%d at %d Hz", mode.width, mode.height, mode.bits_per_pixel, numerator);
        return text;
    }
    auto const rate = static_cast<float>(numerator) / static_cast<float>(denominator);
    format_text(text, "%dx%dx%d at %.2f Hz", mode.width, mode.height, mode.bits_per_pixel, static_cast<double>(rate));
    return text;
}

}
