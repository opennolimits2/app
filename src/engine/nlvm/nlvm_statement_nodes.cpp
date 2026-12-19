#include "engine/nlvm/nlvm_statement_calls.hpp"

#include "engine/nlvm/case_label_stmt.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/default_label_stmt.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"

#include <optional>

namespace engine::nlvm {

namespace {

bool inside_switch(Statement const* parent) {
    if (parent == nullptr) {
        return false;
    }
    auto const* const list = const_cast<Statement*>(parent)->query_switch_statement_list();
    if (list == nullptr) {
        return false;
    }
    auto const* const owner = list->parent;
    if (owner == nullptr) {
        return false;
    }
    return const_cast<Statement*>(owner)->query_switch_statement() != nullptr;
}

}

bool DefaultLabelStmt::resolve(Compiler* compiler) {
    if (resolve_passed != 0) {
        return true;
    }
    if (!inside_switch(parent)) {
        compiler->add_error(CompilerMessageCode::default_outside_switch, nullptr, location);
        return resolve_passed != 0;
    }
    resolve_passed = 1;
    return true;
}

bool CaseLabelStmt::resolve(Compiler* compiler) {
    if (resolve_passed != 0) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    if (!inside_switch(parent)) {
        compiler->add_error(CompilerMessageCode::case_outside_switch, nullptr, location);
        return resolve_passed != 0;
    }
    if (!expression->check_rvalue(compiler)) {
        return resolve_passed != 0;
    }
    auto const character = expression->value_type.single_descriptor_character();
    auto const integral = character == 'B' || character == 'I' || character == 'S' || character == 'C';
    if (!integral) {
        TypeInfo required;
        required.set_descriptor(compiler->int_type_name);
        compiler->add_type_mismatch_error(required, expression->value_type, expression->location);
        return resolve_passed != 0;
    }
    if (expression->checked) {
        ConstantValue constant;
        expression->compute_constant_value(compiler, &constant);
        if (!constant.references_field) {
            resolve_passed = 1;
            return resolve_passed != 0;
        }
    }
    compiler->add_error(CompilerMessageCode::constant_expression_required, nullptr, expression->location);
    return resolve_passed != 0;
}

}
