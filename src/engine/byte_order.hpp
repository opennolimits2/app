#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>

namespace engine::Tools {

void copy_reversed(void* destination, void const* source, std::int32_t size);

template <std::unsigned_integral Integer>
Integer load_big_endian(std::uint8_t const* bytes) {
    Integer value = 0;
    for (std::size_t index = 0; index != sizeof(Integer); ++index) {
        value = static_cast<Integer>((value << 8) | bytes[index]);
    }
    return value;
}

template <std::unsigned_integral Integer>
void store_big_endian(Integer value, std::uint8_t* bytes) {
    for (std::size_t index = sizeof(Integer); index-- != 0;) {
        bytes[index] = static_cast<std::uint8_t>(value);
        value = static_cast<Integer>(value >> 8);
    }
}

}
