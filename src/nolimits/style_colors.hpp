#pragma once

#include "engine/color.hpp"

#include <cstdint>

namespace nolimits {
struct StyleColors {
    static constexpr std::uint32_t CAR = 1u << 0;
    static constexpr std::uint32_t SEAT = 1u << 1;
    static constexpr std::uint32_t HARNESS = 1u << 2;
    static constexpr std::uint32_t BOGIE = 1u << 3;
    static constexpr std::uint32_t CHASSIS = 1u << 4;
    static constexpr std::uint32_t ACCENT = 1u << 5;
    static constexpr std::uint32_t WHEEL = 1u << 6;
    static constexpr std::uint32_t FLOOR = 1u << 7;
    static constexpr std::uint32_t SECOND_ACCENT = 1u << 8;
    static constexpr std::uint32_t SECOND_WHEEL = 1u << 9;

    engine::PackedColor car{0xffffffff};
    engine::PackedColor seat{0xffffffff};
    engine::PackedColor harness{0xffffffff};
    engine::PackedColor bogie{0xffffffff};
    engine::PackedColor chassis{0xffffffff};
    engine::PackedColor accent{0xffffffff};
    engine::PackedColor second_accent{0xffffffff};
    engine::PackedColor wheel{0xff85b0b7};
    engine::PackedColor second_wheel{0xff85b0b7};
    engine::PackedColor floor{0xff1e1e1e};
    std::uint32_t enabled_colors = 0;

    bool operator==(StyleColors const& other) const = default;
    void merge(StyleColors const& source, bool overwrite);
};
}
