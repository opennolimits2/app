#include "engine/nlvm/vm_built_in_type_array_class.hpp"
#include "engine/nlvm/vm_class.hpp"
#include "engine/nlvm/vm_reference_type_array_class.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>

namespace engine::nlvm {

namespace {

constexpr std::uint32_t HEADER_WORDS = 4;
constexpr std::uint32_t MAXIMUM_FOUR_BYTE_LENGTH = 0x7ffffffd;
constexpr std::uint32_t MAXIMUM_EIGHT_BYTE_LENGTH = 0x3ffffffd;

std::uint32_t rounded_to_even(std::uint32_t words) {
    return words + (words & 1);
}

}

std::uint32_t VMBuiltInTypeArrayClass::array_words(std::int32_t length) const {
    if (length < 0) {
        return 0;
    }
    auto const count = static_cast<std::uint32_t>(length);
    switch (element_type) {
    case PrimitiveArrayElementType::boolean_value:
    case PrimitiveArrayElementType::byte_value:
        return rounded_to_even((count + 3) / 4 + HEADER_WORDS);
    case PrimitiveArrayElementType::character:
    case PrimitiveArrayElementType::short_value:
        return rounded_to_even((count + 1) / 2 + HEADER_WORDS);
    case PrimitiveArrayElementType::float_value:
    case PrimitiveArrayElementType::integer:
        if (count > MAXIMUM_FOUR_BYTE_LENGTH) {
            return 0;
        }
        return rounded_to_even(count + HEADER_WORDS);
    case PrimitiveArrayElementType::double_value:
    case PrimitiveArrayElementType::long_value:
        if (count > MAXIMUM_EIGHT_BYTE_LENGTH) {
            return 0;
        }
        return rounded_to_even(count * 2 + HEADER_WORDS);
    }
    return rounded_to_even(HEADER_WORDS);
}

std::uint32_t VMReferenceTypeArrayClass::reference_array_words(std::int32_t length) {
    if (length < 0) {
        return 0;
    }
    return static_cast<std::uint32_t>(length) + (static_cast<std::uint32_t>(length) & 1) + HEADER_WORDS;
}

}
