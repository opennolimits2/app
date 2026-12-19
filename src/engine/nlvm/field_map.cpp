#include "engine/nlvm/field_map.hpp"

#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/variable_declaration.hpp"

#include <cstddef>
#include <unordered_map>
#include <unordered_set>

namespace engine::nlvm {
FieldMap::FieldMap() {
    map.max_load_factor(0.7f);
    map.rehash(static_cast<std::size_t>(256.0f / map.max_load_factor()));
}

std::size_t FieldMap::size() const {
    return map.size();
}
}
