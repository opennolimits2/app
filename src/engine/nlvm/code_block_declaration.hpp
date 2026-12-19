#pragma once

#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstdint>
#include <unordered_set>

namespace engine::nlvm {
struct CodeBlockDeclaration;
struct MethodDeclaration;
struct InitializerBlock;
struct Declaration;

struct CodeBlockDeclaration : Declaration {
    CodeBlockDeclaration(SourceLocation const& location, std::int32_t modifiers_value, Symbol* name_value);
    ~CodeBlockDeclaration() override;

    TypeInfo return_type_info;
    std::int32_t max_local_words = 0;

    CodeBlockDeclaration const* query_code_block_declaration() const override;
    virtual InitializerBlock const* query_initializer_block() const;
    virtual MethodDeclaration const* query_method_declaration() const;
};
}
