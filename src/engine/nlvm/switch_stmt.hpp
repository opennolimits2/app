#pragma once

#include "engine/nlvm/constructor_call_count.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/statement.hpp"
#include "engine/nlvm/switch_stmt_list.hpp"

#include <cstdint>

namespace engine::nlvm {
struct SwitchStmt : Statement {
    SwitchStmt(SourceLocation const& location, ExpressionView* switch_selector, SwitchStmtList* statement_list);

    ExpressionView* selector = nullptr;
    SwitchStmtList* list = nullptr;

    Statement* query_switch_statement() override;
    bool assigns_definitely(Compiler const* compiler, Declaration const* variable) const override;
    bool resolve(Compiler* compiler) override;
    bool generate_code(Compiler* compiler, Assembler* assembler, std::int32_t* first_label, std::int32_t* second_label) override;
    bool resolve_body_calls(Compiler* compiler, bool is_constructor, std::int32_t depth, ConstructorCallCount* call_count) override;
};
}
