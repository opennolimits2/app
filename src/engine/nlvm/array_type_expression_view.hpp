#pragma once

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <cstdint>

namespace engine::nlvm {
struct ArrayTypeExpressionView : ExpressionView {
    ArrayTypeExpressionView(SourceLocation const& location, ExpressionView* element_type_value, std::int32_t dimension_count_value);

    ExpressionView* element_type = nullptr;
    std::int32_t dimension_count = 0;

    bool check_type(Compiler* compiler) override;
    bool check_rvalue(Compiler* compiler) override;
    bool requires_this() const override;
};
}
