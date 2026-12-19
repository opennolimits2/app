#pragma once

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <cstdint>

namespace engine::nlvm {
struct InstanceOfExpressionView : ExpressionView {
    InstanceOfExpressionView(SourceLocation const& location, ExpressionView* operand_value, ExpressionView* type_value, std::int32_t dimensions);
    ~InstanceOfExpressionView() override;

    ExpressionView* operand = nullptr;
    ExpressionView* type = nullptr;
    std::int32_t dimension_count = 0;
    TypeInfo target_type;

    bool check_rvalue(Compiler* compiler) override;
    bool requires_this() const override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;
    bool generate_conditional_jump_code(Compiler* compiler, Assembler* assembler, std::int32_t const* false_label,
                                        std::int32_t const* true_label) const override;
    std::uint16_t emit_instanceof(Compiler* compiler, Assembler* assembler, SourceLocation const& location) const;
};
}
