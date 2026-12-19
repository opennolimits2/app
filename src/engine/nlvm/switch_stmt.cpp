#include "engine/nlvm/switch_stmt.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"

#include <cstdint>
#include <optional>

namespace engine::nlvm {
namespace {
bool is_integral_selector(std::optional<char> character) {
    return character == 'B' || character == 'I' || character == 'S' || character == 'C';
}
}

SwitchStmt::SwitchStmt(SourceLocation const& location, ExpressionView* switch_selector, SwitchStmtList* statement_list) : Statement(location) {
    selector = switch_selector;
    list = statement_list;
    if (statement_list != nullptr) {
        statement_list->parent = this;
    }
}

Statement* SwitchStmt::query_switch_statement() {
    return this;
}

bool SwitchStmt::assigns_definitely(Compiler const* compiler, DeclarationView const* variable) const {
    if (selector->assigns_definitely(compiler, variable)) {
        return true;
    }
    if (list == nullptr) {
        return false;
    }
    return list->assigns_definitely(compiler, variable);
}

bool SwitchStmt::resolve(Compiler* compiler) {
    if (resolve_passed != 0) {
        return true;
    }
    NestingScope scope(compiler);
    auto const* const location = &this->location;
    if (!scope.within_limit(location)) {
        return false;
    }
    compiler->push_flow_scope();
    if (selector->check_rvalue(compiler)) {
        if (!is_integral_selector(selector->value_type.single_descriptor_character())) {
            TypeInfo required;
            required.set_descriptor(compiler->int_type_name);
            compiler->add_type_mismatch_error(required, selector->value_type, *location);
        } else if (list == nullptr) {
            resolve_passed = 1;
        } else {
            auto const contains_declaration = list->contains_declaration;
            if (contains_declaration) {
                compiler->push_local_frame_definition();
            }
            list->selector = selector;
            compiler->switch_depth = static_cast<std::int32_t>(static_cast<std::uint32_t>(compiler->switch_depth) + 1);
            if (list->resolve(compiler)) {
                resolve_passed = 1;
            }
            compiler->switch_depth = static_cast<std::int32_t>(static_cast<std::uint32_t>(compiler->switch_depth) - 1);
            if (contains_declaration) {
                compiler->pop_local_frame_definition();
            }
        }
    }
    compiler->pop_flow_scope();
    compiler->register_flow_object(this);
    return resolve_passed != 0;
}

bool SwitchStmt::generate_code(Compiler* compiler, Assembler* assembler, std::int32_t*, std::int32_t* second_label) {
    if (resolve_passed == 0) {
        return false;
    }
    auto generated = selector->generate_push_value_code(compiler, assembler);
    if (list == nullptr) {
        assembler->append_command(IntermediateOpCode::pop, nullptr, location);
        return generated;
    }
    std::int32_t end_label = assembler->next_label();
    auto const list_generated = list->generate_code(compiler, assembler, &end_label, second_label);
    generated = list_generated && generated;
    assembler->add_jump_command(end_label, IntermediateOpCode::label, nullptr, location);
    return generated;
}

bool SwitchStmt::resolve_body_calls(Compiler* compiler, bool is_constructor, std::int32_t depth, ConstructorCallCount* call_count) {
    if (list == nullptr) {
        *call_count = {};
        return true;
    }
    return list->resolve_body_calls(compiler, is_constructor, next_depth(depth), call_count);
}
}
