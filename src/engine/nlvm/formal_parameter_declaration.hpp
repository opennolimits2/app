#pragma once

#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/local_variable_declaration.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstdint>
#include <unordered_set>

namespace engine::nlvm {
struct Compiler;
struct Declaration;

struct FormalParameterDeclaration : LocalVariableDeclaration {
    FormalParameterDeclaration(SourceLocation const& location, std::int32_t modifiers, ASTObject* type_expression_value,
                               std::int32_t dimension_count_value, Symbol* name_value);
    ~FormalParameterDeclaration() override;

    bool local_state = false;

    bool resolve(Compiler* compiler) override;
    bool assigns_definitely(Compiler const* compiler, Declaration const* declaration) const override;
    bool assigns_possibly(Compiler const* compiler, Declaration const* declaration) const override;
};
}
