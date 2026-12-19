#include "engine/gui/skin_coordinate.hpp"

#include "engine/bitmap.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_font.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/log_function.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <string>
#include <string_view>

namespace engine::gui {
bool SkinCoordinate::parse(std::string const& text) {
    scaling = SkinScaling::scaled;
    if (text.empty()) {
        return false;
    }
    struct AnchorPrefix {
        std::string_view prefix;
        SkinAnchor anchor;
    };
    static constexpr std::array ANCHOR_PREFIXES = {
        AnchorPrefix{.prefix = "HEIGHT/2", .anchor = SkinAnchor::half_height}, AnchorPrefix{.prefix = "HEIGHT", .anchor = SkinAnchor::height},
        AnchorPrefix{.prefix = "WIDTH/2", .anchor = SkinAnchor::half_width},   AnchorPrefix{.prefix = "WIDTH", .anchor = SkinAnchor::width},
        AnchorPrefix{.prefix = "BMWIDTH", .anchor = SkinAnchor::bitmap_width}, AnchorPrefix{.prefix = "BMHEIGHT", .anchor = SkinAnchor::bitmap_height},
    };
    auto const* number = text.data();
    anchor = SkinAnchor::none;
    for (auto const& anchor_prefix : ANCHOR_PREFIXES) {
        if (text.starts_with(anchor_prefix.prefix)) {
            anchor = anchor_prefix.anchor;
            number = text.data() + anchor_prefix.prefix.size();
            break;
        }
    }
    if (*number == 0) {
        value = 0;
        return true;
    }
    char* end = nullptr;
    std::int64_t const parsed = std::strtoll(number, &end, 10);
    value = static_cast<std::int32_t>(std::clamp<std::int64_t>(parsed, std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::max()));
    if (end == number) {
        log_warning("Invalid: '%s'\n", text.c_str());
        return false;
    }
    if (end == nullptr || end[0] == 0 || end[1] == 0) {
        return true;
    }
    auto const first = static_cast<std::uint8_t>(end[0]) & 0xdf;
    auto const second = static_cast<std::uint8_t>(end[1]) & 0xdf;
    if (first == 'L' && second == 'S') {
        scaling = SkinScaling::logical;
        return true;
    }
    if (first == 'P' && second == 'X') {
        scaling = SkinScaling::pixels;
    }
    return true;
}

std::int32_t SkinCoordinate::resolve(std::int32_t width, std::int32_t height) const {
    auto resolved = value;
    if (scaling == SkinScaling::logical) {
        resolved = integer_scale() * resolved;
    } else if (scaling != SkinScaling::pixels) {
        scale_value(resolved, resolved);
    }
    switch (anchor) {
    case SkinAnchor::width:
        return resolved + width;
    case SkinAnchor::height:
        return resolved + height;
    case SkinAnchor::half_width:
        return resolved + width / 2;
    case SkinAnchor::half_height:
        return resolved + height / 2;
    default:
        return resolved;
    }
}

std::int32_t SkinCoordinate::resolve_in_image(std::int32_t width, std::int32_t height, Bitmap const* image) const {
    auto resolved = value;
    if (scaling == SkinScaling::logical) {
        resolved = integer_scale() * resolved;
    }
    switch (anchor) {
    case SkinAnchor::width:
        return resolved + width;
    case SkinAnchor::height:
        return resolved + height;
    case SkinAnchor::half_width:
        return resolved + width / 2;
    case SkinAnchor::half_height:
        return resolved + height / 2;
    case SkinAnchor::bitmap_width:
        return image != nullptr ? image->size.width + resolved : resolved;
    case SkinAnchor::bitmap_height:
        return image != nullptr ? image->size.height + resolved : resolved;
    default:
        return resolved;
    }
}

float SkinCoordinate::resolve_real(float width, float height, float half_width, float half_height) const {
    auto resolved = static_cast<float>(value);
    if (scaling == SkinScaling::logical) {
        resolved = resolved * static_cast<float>(integer_scale());
    } else if (scaling != SkinScaling::pixels) {
        scale_in_place(resolved);
    }
    switch (anchor) {
    case SkinAnchor::width:
        return resolved + width;
    case SkinAnchor::height:
        return resolved + height;
    case SkinAnchor::half_width:
        return half_width + resolved;
    case SkinAnchor::half_height:
        return half_height + resolved;
    default:
        return resolved;
    }
}
}
