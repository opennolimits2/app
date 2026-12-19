#pragma once

#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/statement.hpp"

#include <cstdint>

namespace engine::nlvm {
struct BreakStmt : Statement {
    explicit BreakStmt(SourceLocation const& location);

    Statement* query_break() override;
    bool breaks_before_assignment(Compiler const* compiler, Declaration const* variable) const override;
    bool resolve(Compiler* compiler) override;
    bool generate_code(Compiler* compiler, Assembler* assembler, std::int32_t* first_label, std::int32_t* second_label) override;
};
}
