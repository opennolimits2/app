#include "engine/nlvm/code_block_declaration.hpp"

#include "engine/nlvm/initializer_block.hpp"
#include "engine/nlvm/method_declaration.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstdint>

namespace engine::nlvm {
CodeBlockDeclaration::CodeBlockDeclaration(SourceLocation const& location, std::int32_t modifiers_value, Symbol* name_value)
    : Declaration(location, modifiers_value, name_value) {
}

CodeBlockDeclaration::~CodeBlockDeclaration() = default;

CodeBlockDeclaration const* CodeBlockDeclaration::query_code_block_declaration() const {
    return this;
}

InitializerBlock const* CodeBlockDeclaration::query_initializer_block() const {
    return nullptr;
}

MethodDeclaration const* CodeBlockDeclaration::query_method_declaration() const {
    return nullptr;
}
}
