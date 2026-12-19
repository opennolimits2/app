#pragma once

#include "engine/nlvm/constructor_call_count.hpp"
#include "engine/nlvm/nlvm_statements.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/statement.hpp"

#include <cstdint>
#include <vector>

namespace engine::nlvm {
struct SwitchStmtList : Statement {
    explicit SwitchStmtList(SourceLocation const& location);

    std::vector<Statement*> statements;
    ExpressionView* selector = nullptr;
    std::vector<CaseEntry> case_entries;
    std::int32_t default_index = -1;
    std::int32_t selector_constant = 0;
    bool full_coverage = false;
    bool selector_matches_single_case = false;

    void add_statement(Statement* statement);
    std::int32_t selector_value(ConstantValue const& constant) const;
    SwitchStmtList* query_switch_statement_list() override;
    bool assigns_definitely(Compiler const* compiler, Declaration const* variable) const override;
    bool resolve(Compiler* compiler) override;
    bool generate_code(Compiler* compiler, Assembler* assembler, std::int32_t* first_label, std::int32_t* second_label) override;
    bool resolve_body_calls(Compiler* compiler, bool is_constructor, std::int32_t depth, ConstructorCallCount* call_count) override;
};
}
