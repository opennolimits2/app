#include "engine/lowlevelshader/identifier_pool.hpp"

#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

namespace engine::lowlevelshader {
char const* IdentifierPool::intern(char const* text) {
    auto const& interned = *identifiers.emplace(text).first;
    return interned.empty() ? empty_identifier() : interned.c_str();
}
}
