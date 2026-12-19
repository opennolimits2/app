#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstdint>

namespace engine::nlvm {
struct ConstantCharExpressionView : ExpressionView {
    ConstantCharExpressionView(SourceLocation const& location, Symbol* initial_symbol);

    IntrusivePointer<Symbol> symbol;
    std::uint16_t value = 0;

    bool check_rvalue(Compiler* compiler) override;
    void compute_constant_value(Compiler* compiler, ConstantValue* constant) const override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;
};
}
