#include "engine/nlvm/declaration_scope.hpp"

#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <cstdint>
#include <unordered_map>
#include <unordered_set>

namespace engine::nlvm {
DeclarationScope::DeclarationScope(std::int32_t first_local_index_value) : first_local_index(first_local_index_value) {
    map.max_load_factor(0.7f);
    map.rehash(0x5b);
}
}
