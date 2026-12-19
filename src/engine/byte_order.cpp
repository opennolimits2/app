#include "engine/byte_order.hpp"

#include <cstdint>
#include <utility>

namespace engine::Tools {

void copy_reversed(void* destination, void const* source, std::int32_t size) {
    auto* target = static_cast<std::uint8_t*>(destination);
    auto const* origin = static_cast<std::uint8_t const*>(source);
    if (target == origin) {
        for (std::int32_t front = 0, back = size - 1; front < back; ++front, --back) {
            std::swap(target[front], target[back]);
        }
        return;
    }
    for (std::int32_t index = 0; index < size; ++index) {
        target[index] = origin[size - 1 - index];
    }
}
}
