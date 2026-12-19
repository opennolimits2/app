#pragma once

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <cstdint>

namespace engine::nlvm {
struct ConstantBoolExpressionView : ExpressionView {
    ConstantBoolExpressionView(SourceLocation const& location, std::uint8_t initial_value);

    std::uint8_t value = 0;

    bool check(Compiler* compiler) override;
    bool check_rvalue(Compiler* compiler) override;
    void compute_constant_value(Compiler* compiler, ConstantValue* constant) const override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;
};
}
