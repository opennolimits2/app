#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <string>

namespace engine::nlvm {
struct BinaryExpressionView : ExpressionView {
    BinaryExpressionView(SourceLocation const& location, ExpressionView* left_value, ExpressionView* right_value);

    ExpressionView* left = nullptr;
    ExpressionView* right = nullptr;

    bool assigns_definitely(Compiler const* compiler, Declaration const* variable) const override;
    bool assigns_possibly(Compiler const* compiler, Declaration const* variable) const override;
    bool requires_this() const override;

protected:
    template <typename Operation, typename Select>
    bool generate_arithmetic_code(Operation operation, Compiler* compiler, Assembler* assembler, Select select) const;
    template <typename Operation, typename Combine>
    void compute_arithmetic_constant(Operation operation, Compiler* compiler, ConstantValue* constant, char const* error, Combine combine) const;
    bool check_integral_arithmetic(Compiler* compiler, std::string& message);
    bool check_logic_operands(Compiler* compiler, bool scoping_constant, char const* message_prefix);
};
}
