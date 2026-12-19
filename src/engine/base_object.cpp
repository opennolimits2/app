#include "engine/base_object.hpp"

#include <cstddef>

namespace engine {

BaseObject::~BaseObject() = default;

bool BaseObject::equals(BaseObject const* other) const {
    return this == other;
}

void const* BaseObject::query_interface(void const* identifier) const {
    if (identifier == base_object_interface_identifier()) {
        return this;
    }
    return nullptr;
}

void const* base_object_interface_identifier() {
    static constexpr std::byte IDENTIFIER{};
    return &IDENTIFIER;
}

}
