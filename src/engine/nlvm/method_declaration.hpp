#pragma once

#include "engine/file_path.hpp"
#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/code_block_declaration.hpp"
#include "engine/nlvm/method_extras.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstdint>
#include <string>
#include <unordered_set>

namespace engine::nlvm {
struct Compiler;
struct ClassDeclaration;
struct CodeBlockDeclaration;
struct MethodDeclaration;
struct FormalParameterList;
struct ExpressionView;
struct Assembler;

struct MethodDeclaration : CodeBlockDeclaration {
    MethodDeclaration(SourceLocation const& location, bool constructor_flag, std::int32_t method_modifiers, ExpressionView* return_type,
                      std::int32_t return_dimensions, Symbol* method_name, FormalParameterList* parameter_list, ASTObject* method_body,
                      MethodExtras const* method_extras);
    ~MethodDeclaration() override;

    ExpressionView* return_type_expression = nullptr;
    FormalParameterList* parameters = nullptr;
    ASTObject* body = nullptr;
    Symbol* method_descriptor = nullptr;
    std::string super_class_binary_name;
    MethodExtras extras;
    std::int32_t return_dimension_count = 0;
    bool is_constructor = false;
    bool implicit_super_call = false;

    MethodDeclaration const* query_method_declaration() const override;
    bool check(Compiler* compiler) override;
    bool resolve(Compiler* compiler) override;
    bool generate_code(Compiler* compiler, Assembler* assembler);
    bool implemented_in(ClassDeclaration* const* begin, ClassDeclaration* const* end) const;
};
}
