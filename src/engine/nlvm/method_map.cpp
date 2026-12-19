#include "engine/nlvm/method_map.hpp"

#include "engine/nlvm/method_declaration.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <cstddef>
#include <unordered_map>
#include <unordered_set>

namespace engine::nlvm {
MethodMap::MethodMap() {
    map.max_load_factor(0.7f);
    map.rehash(static_cast<std::size_t>(256.0f / map.max_load_factor()));
}
}
