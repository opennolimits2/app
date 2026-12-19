#pragma once

#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/statement.hpp"

#include <cstdint>

namespace engine::nlvm {
struct DefaultLabelStmt : Statement {
    explicit DefaultLabelStmt(SourceLocation const& location);

    Statement* query_default_label() override;
    bool resolve(Compiler* compiler) override;
    bool generate_code(Compiler* compiler, Assembler* assembler, std::int32_t* first_label, std::int32_t* second_label) override;
};
}
