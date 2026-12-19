#include "engine/nlvm/nlvm_class_file.hpp"

#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/utf8_constant.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace engine::nlvm {
bool ConstantInfo::utf8_equals(char const* text) const {
    return static_cast<Utf8Constant const*>(this)->text == text;
}

std::uint32_t ConstantInfo::field_reference_key(std::uint16_t class_index, std::uint16_t name_and_type_index) {
    return static_cast<std::uint32_t>(class_index) | (static_cast<std::uint32_t>(name_and_type_index) << 16);
}
}
