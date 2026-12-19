#include "engine/nlvm/nlvm_expressions.hpp"

#include "engine/nlvm/vm_state.hpp"

#include <cstdint>

namespace engine::nlvm {
bool ConstantNumber::fits(NumericConversion conversion) const {
    switch (conversion) {
    case NumericConversion::char_to_short:
    case NumericConversion::short_to_char:
        return static_cast<std::int16_t>(character()) >= 0;
    case NumericConversion::int_to_short:
        return integer == static_cast<std::int16_t>(integer);
    case NumericConversion::char_to_byte:
        return character() <= 0x7f;
    case NumericConversion::int_to_byte:
        return integer == static_cast<std::int8_t>(integer);
    case NumericConversion::short_to_byte:
        return character() == static_cast<std::uint16_t>(static_cast<std::int8_t>(character()));
    case NumericConversion::byte_to_char:
        return static_cast<std::int8_t>(character()) >= 0;
    case NumericConversion::int_to_char:
        return (static_cast<std::uint32_t>(integer) >> 16) == 0;
    default:
        return true;
    }
}
}
