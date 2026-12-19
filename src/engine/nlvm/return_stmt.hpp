#pragma once

#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/statement.hpp"

#include <cstdint>

namespace engine::nlvm {
struct ReturnStmt : Statement {
    ReturnStmt(SourceLocation const& location, ExpressionView* returned_expression);

    ExpressionView* expression = nullptr;

    bool resolve(Compiler* compiler) override;
    bool generate_code(Compiler* compiler, Assembler* assembler, std::int32_t* first_label, std::int32_t* second_label) override;

private:
    static bool is_descriptor_character(TypeInfo const& type, char character);
};
}
