#include "engine/nlvm/symbol.hpp"

#include "engine/nlvm/nlvm_references.hpp"

#include <string>

namespace engine::nlvm {
Symbol::Symbol(char const* text) : name(text) {
    hash = java_name_hash(name.data(), name.size());
}

Symbol::Symbol(std::string const& text) : name(text) {
    hash = java_name_hash(name.data(), name.size());
}
}
