#pragma once

#include <array>
#include <cstddef>

namespace nolimits {

template <std::size_t... sizes>
consteval auto joined_text(char const (&... parts)[sizes]) {
    std::array<char, (sizes + ...) - sizeof...(sizes) + 1> text{};
    std::size_t position = 0;
    auto const append = [&](char const* part, std::size_t size) {
        for (std::size_t index = 0; index + 1 < size; ++index) {
            text[position++] = part[index];
        }
    };
    (append(parts, sizes), ...);
    return text;
}

}
