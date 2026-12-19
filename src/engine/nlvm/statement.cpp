#include "engine/nlvm/statement.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"

#include <cstdint>

namespace engine::nlvm {
std::int32_t Statement::next_depth(std::int32_t depth) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(depth) + 1);
}

Statement::Statement(SourceLocation const& location_value) : ASTObjectWithLocation(location_value) {
}

Statement* Statement::query_break() {
    return nullptr;
}

Statement* Statement::query_case_label() {
    return nullptr;
}

Statement* Statement::query_default_label() {
    return nullptr;
}

Statement* Statement::query_switch_statement() {
    return nullptr;
}

Statement* Statement::query_switch_statement_list() {
    return nullptr;
}

bool Statement::breaks_before_assignment(Compiler const*, DeclarationView const*) const {
    return false;
}

bool Statement::resolve_body_calls(Compiler*, bool, std::int32_t, ConstructorCallCount* call_count) {
    *call_count = {};
    return true;
}

bool Statement::is_empty() const {
    return false;
}

bool Statement::starts_label_group() {
    return query_case_label() != nullptr || query_default_label() != nullptr;
}
}
