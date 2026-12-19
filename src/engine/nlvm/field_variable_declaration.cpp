#include "engine/nlvm/field_variable_declaration.hpp"

#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/method_extras.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/nlvm/variable_declaration.hpp"

#include <cstdint>
#include <string>

namespace engine::nlvm {
FieldVariableDeclaration::FieldVariableDeclaration(SourceLocation const& location, std::int32_t modifiers, ExpressionView* type_expression_value,
                                                   std::int32_t dimensions, Symbol* name_value, ASTObject* initial_value,
                                                   MethodExtras const* method_extras)
    : VariableDeclaration(location, modifiers, name_value, static_cast<ExpressionView*>(initial_value), VariableFlag{}),
      type_expression(type_expression_value), dimension_count(dimensions), extras(*method_extras) {
}

FieldVariableDeclaration::~FieldVariableDeclaration() = default;

bool FieldVariableDeclaration::is_default_constant(TypeInfo const& type, ConstantValue const& constant) {
    if (type.type != TypeInfoType::descriptor) {
        return false;
    }
    auto const& name = type.descriptor->name;
    if (name.size() >= 2) {
        return (name[0] == 'L' || name[0] == '[') && constant.number.integer == 0;
    }
    if (name.size() != 1) {
        return false;
    }
    switch (name[0]) {
    case 'I':
    case 'L':
        return constant.number.integer == 0;
    case 'F':
        return constant.number.single == 0.0f;
    case 'D':
        return constant.number.wide == 0.0;
    case 'Z':
    case 'B':
        return constant.number.boolean() == 0;
    case 'C':
    case 'S':
        return constant.number.character() == 0;
    case 'J':
        return constant.number.long_integer == 0;
    default:
        return false;
    }
}

FieldVariableDeclaration const* FieldVariableDeclaration::query_field_variable_declaration() const {
    return this;
}

bool FieldVariableDeclaration::assigns_definitely(Compiler const*, Declaration const* declaration) const {
    return declaration == this;
}
}
