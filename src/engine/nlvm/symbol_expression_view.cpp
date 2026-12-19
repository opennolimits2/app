#include "engine/nlvm/symbol_expression_view.hpp"

#include "engine/allege.hpp"
#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/code_block_declaration.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_list_view.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/method_declaration.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_references.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/nlvm/variable_declaration.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace engine::nlvm {
SymbolExpressionView::SymbolExpressionView(SourceLocation const& location, Symbol* name_value)
    : ExpressionView(location), name(IntrusivePointer<Symbol>::retained(name_value)) {}

bool SymbolExpressionView::generate_pre_method_call_code(Compiler*, Assembler* assembler) const {
    auto const loads = loads_this;
    if (loads && (member_declaration->modifiers & 0x8) == 0) {
        assembler->add_local_command(0, IntermediateOpCode::load_reference, nullptr, location);
    }
    return loads;
}

ExpressionView const* SymbolExpressionView::as_symbol_expression() const {
    return this;
}

bool SymbolExpressionView::refers_to(Compiler const*, DeclarationView const* variable) const {
    return declaration == variable;
}

bool SymbolExpressionView::is_this() const {
    return keyword == ConstructorCall::this_call;
}

bool SymbolExpressionView::is_super() const {
    return keyword == ConstructorCall::super_call;
}

bool SymbolExpressionView::requires_this() const {
    auto const member_requires_this = member_declaration != nullptr && (member_declaration->modifiers & 0x8) == 0;
    if (declaration == nullptr || (declaration->modifiers & 0x8) != 0) {
        return member_requires_this;
    }
    auto const* owner = const_cast<VariableDeclaration*>(declaration->query_variable_declaration());
    if (owner == nullptr || !has_flag(owner->variable_flags, VariableFlag::local)) {
        return true;
    }
    return member_requires_this;
}

bool SymbolExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    if (generate_push_constant_code(compiler, assembler)) {
        return true;
    }
    auto const location = this->location;
    if (declaration != nullptr) {
        if (auto* target = const_cast<VariableDeclaration*>(declaration->query_variable_declaration())) {
            return target->generate_push_value_code(compiler, assembler, 0, &location);
        }
    }
    if (value_type.type == TypeInfoType::descriptor && value_type.descriptor->name == "L;") {
        assembler->append_command(IntermediateOpCode::push_null, nullptr, location);
        return true;
    }
    if (same_name(name.get(), compiler->this_name) || same_name(name.get(), compiler->super_name)) {
        assembler->add_local_command(0, IntermediateOpCode::load_reference, nullptr, location);
        return true;
    }
    compiler->add_internal_error("unknown state in SymbolExpression::generatePushRValueCode", location);
    return false;
}

bool SymbolExpressionView::generate_pre_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const {
    if (!is_variable) {
        return false;
    }
    if (declaration != nullptr) {
        if (auto* target = const_cast<VariableDeclaration*>(declaration->query_variable_declaration())) {
            return target->generate_pre_store_code(compiler, assembler, 0, keep_value, &location);
        }
    }
    compiler->add_internal_error("unknown state in SymbolExpression::generatePreStoreLValueCode", location);
    return false;
}

bool SymbolExpressionView::generate_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const {
    if (!is_variable) {
        return false;
    }
    if (declaration != nullptr) {
        if (auto* target = const_cast<VariableDeclaration*>(declaration->query_variable_declaration())) {
            return target->generate_store_code(compiler, assembler, keep_value, &location);
        }
    }
    compiler->add_internal_error("unknown state in SymbolExpression::generateStoreLValueCode", location);
    return false;
}

namespace {
constexpr std::int32_t final_modifier = 0x10;

constexpr std::int32_t static_modifier = 0x8;

constexpr std::int32_t private_modifier = 0x2;

char const* const invalid_constant_text = "invalid const rvalue type";

char const* symbol_text(NameView const* name) {
    if (name == nullptr) {
        return nullptr;
    }
    return name->name.c_str();
}
}

SymbolExpressionView::~SymbolExpressionView() = default;

bool SymbolExpressionView::check_type(Compiler* compiler) {
    if (resolved) {
        return true;
    }
    resolved = compiler->check_get_package_type(&location, name.get(), &value_type);
    return resolved;
}

bool SymbolExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    if (!is_variable) {
        if (!compiler->check_get_declaration(&location, name.get(),
                                             const_cast<Declaration**>(&declaration),
                                             &value_type)) {
            return is_value;
        }
    }
    is_value = true;
    if (declaration == nullptr) {
        if (same_name(name.get(), compiler->null_name)) {
            checked = true;
            conversion_mode = 3;
        } else if (same_name(name.get(), compiler->this_name)) {
            checked = true;
            conversion_mode = 2;
        } else if (same_name(name.get(), compiler->super_name)) {
            conversion_mode = 1;
        }
        return is_value;
    }
    auto* const variable = const_cast<VariableDeclaration*>(declaration->query_variable_declaration());
    if (variable == nullptr) {
        return is_value;
    }
    is_value = compiler->check_variable_use(&location, variable);
    if (is_value && (variable->modifiers & final_modifier) != 0 && variable->initializer != nullptr) {
        checked = variable->initializer->checked;
    }
    if (has_flag(variable->variable_flags, VariableFlag::local)) {
        return is_value;
    }
    if ((variable->modifiers & static_modifier) != 0) {
        return is_value;
    }
    if (compiler->is_static_context()) {
        compiler->add_error(CompilerMessageCode::non_static_variable_from_static_context, symbol_text(name.get()), location);
        is_value = false;
    }
    return is_value;
}

bool SymbolExpressionView::check_lvalue(Compiler* compiler) {
    if (is_variable) {
        return true;
    }
    if (!is_value) {
        if (!compiler->check_get_declaration(&location, name.get(),
                                             const_cast<Declaration**>(&declaration),
                                             &value_type)) {
            return is_variable;
        }
    }
    is_variable = true;
    if (declaration == nullptr) {
        if (same_name(name.get(), compiler->null_name)) {
            compiler->add_error(CompilerMessageCode::final_variable_assignment, symbol_text(name.get()), location);
            is_variable = false;
        } else if (same_name(name.get(), compiler->this_name)) {
            is_variable = false;
            auto const in_static_context = compiler->is_static_context();
            compiler->add_error(in_static_context ? CompilerMessageCode::non_static_variable_from_static_context : CompilerMessageCode::final_variable_assignment, symbol_text(name.get()),
                                location);
        }
        return is_variable;
    }
    auto* const variable = const_cast<VariableDeclaration*>(declaration->query_variable_declaration());
    if (variable == nullptr) {
        return is_variable;
    }
    if ((variable->modifiers & final_modifier) != 0) {
        is_variable = compiler->check_variable_assignment(&location, variable);
    }
    if (has_flag(variable->variable_flags, VariableFlag::local)) {
        return is_variable;
    }
    if ((variable->modifiers & static_modifier) != 0) {
        return is_variable;
    }
    if (compiler->is_static_context()) {
        compiler->add_error(CompilerMessageCode::non_static_variable_from_static_context, symbol_text(name.get()), location);
        is_variable = false;
    }
    return is_variable;
}

bool SymbolExpressionView::check_method(Compiler* compiler, ExpressionListView const* arguments) {
    if (loads_this) {
        return true;
    }
    auto* const scope = compiler->class_definition;
    member_declaration = nullptr;
    declaring_class = nullptr;
    auto* const method = scope->find_method(compiler, scope, name.get(), arguments, &declaring_class, &keyword,
                                              &location, true);
    member_declaration = static_cast<DeclarationView const*>(method);
    if (method == nullptr) {
        return loads_this;
    }
    value_type.assign(method->return_type_info);
    loads_this = true;
    if ((method->modifiers & static_modifier) == 0 && compiler->is_static_context()) {
        compiler->add_error(CompilerMessageCode::non_static_method_from_static_context, symbol_text(name.get()), location);
        loads_this = false;
    }
    return loads_this;
}

void SymbolExpressionView::compute_constant_value(Compiler* compiler, ConstantValue* constant) const {
    if (declaration != nullptr) {
        auto* const variable = const_cast<VariableDeclaration*>(declaration->query_variable_declaration());
        if (variable != nullptr) {
            auto* const initializer = variable->initializer;
            initializer->compute_constant_value(compiler, constant);
            return;
        }
    }
    if (same_name(name.get(), compiler->null_name)) {
        constant->number.integer = 0;
        return;
    }
    if (same_name(name.get(), compiler->this_name)) {
        constant->number.integer = 1;
        return;
    }
    Tools::intern_error(invalid_constant_text);
}

bool SymbolExpressionView::generate_method_call_code(Compiler*, Assembler* assembler) const {
    if (!loads_this) {
        return false;
    }
    auto const* const method = static_cast<MethodDeclaration const*>(member_declaration);
    auto const& method_declaration = *method;
    std::string const descriptor_text(method->method_descriptor->name);
    auto const& owner_name = declaring_class->type_info.descriptor->name;
    auto const& member = method_declaration.name->name;
    auto const& location = this->location;
    if ((method_declaration.modifiers & static_modifier) != 0) {
        auto const argument_words = parse_method_signature(0, descriptor_text.c_str(), nullptr, nullptr, nullptr);
        char result_type;
        auto const result_words = parse_method_return_type(descriptor_text.c_str(), &result_type, nullptr, nullptr);
        auto const index = assembler->static_method_constant_index(location, owner_name, member, descriptor_text);
        if (index == 0) {
            return false;
        }
        assembler->add_static_method_command(index, argument_words, result_words, location, assembler->debug ? member.c_str() : nullptr);
        return true;
    }
    auto const argument_words = parse_method_signature(1, descriptor_text.c_str(), nullptr, nullptr, nullptr);
    char result_type;
    auto const result_words = parse_method_return_type(descriptor_text.c_str(), &result_type, nullptr, nullptr);
    auto const is_private = (method_declaration.modifiers & private_modifier) != 0;
    auto const is_special = is_private || keyword != ConstructorCall::none || (declaring_class->modifiers & final_modifier) != 0 ||
                            (method_declaration.modifiers & final_modifier) != 0;
    if (is_special) {
        auto const index = assembler->special_method_constant_index(location, owner_name, member, descriptor_text);
        if (index == 0) {
            return false;
        }
        assembler->add_method_command(IntermediateOpCode::invoke_special, index, argument_words, result_words, location, member.c_str());
        return true;
    }
    auto const index = assembler->virtual_method_constant_index(location, owner_name, member, descriptor_text);
    if (index == 0) {
        return false;
    }
    assembler->add_method_command(IntermediateOpCode::invoke_virtual, index, argument_words, result_words, location, member.c_str());
    return true;
}
}
