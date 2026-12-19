#pragma once

#include "engine/nlvm/constructor_call_count.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/statement.hpp"

#include <cstdint>

namespace engine::nlvm {
struct ExprStmt : Statement {
    ExprStmt(SourceLocation const& location, ExpressionView* statement_expression);

    ExpressionView* expression = nullptr;
    bool is_this_call = false;
    bool is_super_call = false;

    bool assigns_definitely(Compiler const* compiler, Declaration const* variable) const override;
    bool assigns_possibly(Compiler const* compiler, Declaration const* variable) const override;
    bool resolve(Compiler* compiler) override;
    bool generate_code(Compiler* compiler, Assembler* assembler, std::int32_t* first_label, std::int32_t* second_label) override;
    bool resolve_body_calls(Compiler* compiler, bool is_constructor, std::int32_t depth, ConstructorCallCount* call_count) override;
};
}
