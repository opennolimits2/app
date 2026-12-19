#pragma once

#include <cstdint>
#include <vector>

namespace engine {

struct BitMatrix {
    std::vector<std::uint32_t> words;
    std::int32_t width = 0;
    std::int32_t height = 0;

    void clear();
    void resize(std::int32_t new_width, std::int32_t new_height);
    bool get(std::int32_t x, std::int32_t y) const;
    void set(std::int32_t x, std::int32_t y, bool value);
};

}
