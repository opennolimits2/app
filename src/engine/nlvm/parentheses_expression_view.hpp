#pragma once

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <cstdint>

namespace engine::nlvm {
struct ParenthesesExpressionView : ExpressionView {
    ParenthesesExpressionView(SourceLocation const& location, ExpressionView* inner_value);

    ExpressionView* inner = nullptr;

    bool assigns_definitely(Compiler const* compiler, Declaration const* variable) const override;
    bool assigns_possibly(Compiler const* compiler, Declaration const* variable) const override;
    bool check_rvalue(Compiler* compiler) override;
    bool check_lvalue(Compiler* compiler) override;
    void compute_constant_value(Compiler* compiler, ConstantValue* constant) const override;
    bool refers_to(Compiler const* compiler, Declaration const* variable) const override;
    bool requires_this() const override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;
    bool generate_conditional_jump_code(Compiler* compiler, Assembler* assembler, std::int32_t const* false_label,
                                        std::int32_t const* true_label) const override;
    bool generate_pre_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const override;
    bool generate_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const override;
};
}
