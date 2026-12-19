#include "engine/nlvm/method_declaration.hpp"

#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/code_block_declaration.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/formal_parameter_list.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstdint>

namespace engine::nlvm {
MethodDeclaration const* MethodDeclaration::query_method_declaration() const {
    return this;
}

MethodDeclaration::MethodDeclaration(SourceLocation const& location, bool constructor_flag, std::int32_t method_modifiers,
                                     ExpressionView* return_type, std::int32_t return_dimensions, Symbol* method_name,
                                     FormalParameterList* parameter_list, ASTObject* method_body, MethodExtras const* method_extras)
    : CodeBlockDeclaration(location, method_modifiers, method_name), return_type_expression(return_type), parameters(parameter_list),
      body(method_body), extras(*method_extras), return_dimension_count(return_dimensions), is_constructor(constructor_flag) {
}

MethodDeclaration::~MethodDeclaration() = default;
}
