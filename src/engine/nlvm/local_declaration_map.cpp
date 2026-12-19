#include "engine/nlvm/local_declaration_map.hpp"

#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <unordered_map>

namespace engine::nlvm {
LocalDeclarationMap::LocalDeclarationMap() {
    map.max_load_factor(0.7f);
    map.rehash(0x5b);
}
}
