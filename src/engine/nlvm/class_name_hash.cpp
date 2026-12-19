#include "engine/nlvm/class_name_hash.hpp"

#include "engine/nlvm/class_name.hpp"
#include "engine/nlvm/nlvm_references.hpp"
#include "engine/nlvm/vm_exception.hpp"

#include <algorithm>
#include <cstddef>
#include <string>

namespace engine::nlvm {
std::size_t ClassNameHash::operator()(std::string const& name) const {
    return java_name_hash(name.data(), name.size());
}

std::size_t ClassNameHash::operator()(ClassName const& name) const {
    return name.name_hash;
}
}
