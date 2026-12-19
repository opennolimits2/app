#include "engine/nlvm/field_reference.hpp"

#include "engine/nlvm/nlvm_references.hpp"
#include "engine/nlvm/vm_exception.hpp"

#include <algorithm>
#include <string>

namespace engine::nlvm {
std::string FieldReference::description(std::string const& owner_name) const {
    std::string result = readable_type_name(signature.c_str());
    result.push_back(' ');
    result.append(owner_name);
    result.push_back('.');
    result.append(name);
    return result;
}

FieldReference::FieldReference(char const* field_name, char const* field_signature) {
    set(field_name, field_signature);
}

FieldReference::FieldReference(std::string const& field_name, std::string const& field_signature) {
    set(field_name.c_str(), field_signature.c_str());
}
}
