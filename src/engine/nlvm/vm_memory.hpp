#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace engine::nlvm {
inline constexpr std::size_t ARRAY_LENGTH_WORD = 2;

inline constexpr std::size_t array_elements_word = 4;

template <typename Value>
Value load_value(void const* address) {
    Value value;
    std::memcpy(&value, address, sizeof(Value));
    return value;
}

template <typename Value>
void store_value(void* address, Value const& value) {
    std::memcpy(address, &value, sizeof(Value));
}

inline std::byte* array_elements(std::uint32_t* words) {
    return reinterpret_cast<std::byte*>(words + array_elements_word);
}

inline std::byte const* array_elements(std::uint32_t const* words) {
    return reinterpret_cast<std::byte const*>(words + array_elements_word);
}

template <typename Element>
Element load_element(std::uint32_t const* words, std::size_t index) {
    return load_value<Element>(array_elements(words) + index * sizeof(Element));
}

template <typename Element>
void store_element(std::uint32_t* words, std::size_t index, Element value) {
    store_value(array_elements(words) + index * sizeof(Element), value);
}

}
