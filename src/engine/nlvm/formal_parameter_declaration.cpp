#include "engine/nlvm/formal_parameter_declaration.hpp"

#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/local_variable_declaration.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/nlvm/variable_declaration.hpp"

#include <cstdint>

namespace engine::nlvm {
bool FormalParameterDeclaration::resolve(Compiler* compiler) {
    auto& declaration = *this;
    declaration.resolve_passed = 0;
    if (declaration.check_passed == 0) {
        return declaration.resolve_passed != 0;
    }
    auto const& location = declaration.location;
    if (compiler->check_type_definition(location, declaration.type_info) &&
        compiler->check_type_access(location, declaration.type_info, compiler->class_definition) &&
        compiler->check_and_define_formal_parameter(&location, this)) {
        compiler->register_flow_object(static_cast<ASTObject*>(this));
        declaration.resolve_passed = 1;
    }
    return declaration.resolve_passed != 0;
}

bool FormalParameterDeclaration::assigns_definitely(Compiler const*, Declaration const* declaration) const {
    return declaration == this;
}

bool FormalParameterDeclaration::assigns_possibly(Compiler const*, Declaration const* declaration) const {
    return declaration == this;
}

FormalParameterDeclaration::FormalParameterDeclaration(SourceLocation const& location, std::int32_t modifiers, ASTObject* type_expression_value,
                                                       std::int32_t dimension_count_value, Symbol* name_value)
    : LocalVariableDeclaration(location, modifiers, type_expression_value, dimension_count_value, name_value, nullptr) {
    variable_flags = VariableFlag::local;
}

FormalParameterDeclaration::~FormalParameterDeclaration() = default;
}
