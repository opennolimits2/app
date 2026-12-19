#include "engine/nlvm/vm_reference_type_array_class.hpp"

#include "engine/nlvm/vm_class.hpp"
#include "engine/nlvm/vm_memory.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>

namespace engine::nlvm {
VMReferenceTypeArrayClass* VMReferenceTypeArrayClass::as_reference_type_array_class() {
    return this;
}

std::uint32_t VMReferenceTypeArrayClass::object_words(void const* object) const {
    return reference_array_words(static_cast<std::int32_t>(static_cast<std::uint32_t const*>(object)[ARRAY_LENGTH_WORD]));
}

std::uint64_t VMReferenceTypeArrayClass::reference_count(std::uint32_t const* object) const {
    auto const length = static_cast<std::int64_t>(static_cast<std::int32_t>(object[ARRAY_LENGTH_WORD]));
    return superclass->reference_count(object) + static_cast<std::uint64_t>(length);
}

std::uint32_t VMReferenceTypeArrayClass::reference_at(std::uint32_t const* object, std::uint64_t index) const {
    auto const length = static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(object[ARRAY_LENGTH_WORD])));
    if (length <= index) {
        return superclass->reference_at(object, index - length);
    }
    return object[array_elements_word + index];
}

VMReferenceTypeArrayClass::VMReferenceTypeArrayClass(VMClass const* object_base_class, VMClass const* component)
    : VMArrayClass(object_base_class), component_class(component) {}
}
