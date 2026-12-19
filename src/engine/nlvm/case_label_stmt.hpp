#pragma once

#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/statement.hpp"

#include <cstdint>

namespace engine::nlvm {
struct CaseLabelStmt : Statement {
    CaseLabelStmt(SourceLocation const& location, ExpressionView* label_expression);

    ExpressionView* expression = nullptr;

    Statement* query_case_label() override;
    bool resolve(Compiler* compiler) override;
    bool generate_code(Compiler* compiler, Assembler* assembler, std::int32_t* first_label, std::int32_t* second_label) override;
};
}
