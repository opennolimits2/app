#pragma once

#include "engine/vector.hpp"

#include <cstdint>

namespace engine::gui {
struct RowSpan {
    std::int32_t left = 0;
    std::int32_t right = 0;

    void widen(std::int32_t x);
};
}
