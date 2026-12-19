#include "engine/nlvm/vm_built_in_type_array_class.hpp"

#include "engine/nlvm/vm_class.hpp"
#include "engine/nlvm/vm_memory.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>

namespace engine::nlvm {
VMBuiltInTypeArrayClass* VMBuiltInTypeArrayClass::as_built_in_type_array_class() {
    return this;
}

std::uint32_t VMBuiltInTypeArrayClass::object_words(void const* object) const {
    return array_words(static_cast<std::int32_t>(static_cast<std::uint32_t const*>(object)[ARRAY_LENGTH_WORD]));
}

std::uint64_t VMBuiltInTypeArrayClass::reference_count(std::uint32_t const* object) const {
    return superclass->reference_count(object);
}

std::uint32_t VMBuiltInTypeArrayClass::reference_at(std::uint32_t const* object, std::uint64_t index) const {
    return superclass->reference_at(object, index);
}

VMBuiltInTypeArrayClass::VMBuiltInTypeArrayClass(PrimitiveArrayElementType type, VMClass const* object_base_class) : VMArrayClass(object_base_class) {
    element_type = type;
    primitive_element = true;
}
}
