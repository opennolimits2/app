#include "engine/nlvm/variable_declaration.hpp"

#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/field_variable_declaration.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstdint>

namespace engine::nlvm {
VariableDeclaration const* VariableDeclaration::query_variable_declaration() const {
    return this;
}

FieldVariableDeclaration const* VariableDeclaration::query_field_variable_declaration() const {
    return nullptr;
}

VariableDeclaration::VariableDeclaration(SourceLocation const& location, std::int32_t modifiers_value, Symbol* name_value,
                                         ExpressionView* initializer_value, VariableFlag variable_flags_value)
    : Declaration(location, modifiers_value, name_value), initializer(initializer_value), variable_flags(variable_flags_value) {
}

VariableDeclaration::~VariableDeclaration() = default;
}
