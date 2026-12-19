#include "engine/nlvm/vm_class.hpp"

#include "engine/allege.hpp"
#include "engine/nlvm/field_reference.hpp"
#include "engine/nlvm/nlvm_class_file.hpp"
#include "engine/nlvm/virtual_machine.hpp"

#include <cstdint>
#include <string>

namespace engine::nlvm {
namespace {
FieldType field_type_from_descriptor(char first_character) {
    switch (first_character) {
    case 'B':
    case 'C':
    case 'I':
    case 'S':
    case 'Z':
        return FieldType::integer;
    case 'D':
        return FieldType::double_value;
    case 'F':
        return FieldType::float_value;
    case 'J':
        return FieldType::long_value;
    case 'L':
    case '[':
        return FieldType::reference;
    default:
        ASSERT(first_character == 'I' || first_character == 'B' || first_character == 'S' || first_character == 'C' || first_character == 'Z');
        return FieldType::integer;
    }
}
}

FieldRecord::FieldRecord(std::string const& field_name, std::string const& descriptor, std::uint32_t flags)
    : word(0xffffffffu), reference(field_name, descriptor), access_flags(flags) {
    if (descriptor.empty()) {
        is_reference = false;
    }
    ASSERT(!descriptor.empty());
    auto const first_character = descriptor[0];
    is_reference = first_character == 'L' || first_character == '[';
    type = field_type_from_descriptor(first_character);
}
}
