#pragma once

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_list_view.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <cstdint>

namespace engine::nlvm {
struct ExpressionListView;

struct NewArrayExpressionView : ExpressionView {
    NewArrayExpressionView(SourceLocation const& location, ExpressionView* type_value, ExpressionListView const* dimensions_value,
                           std::int32_t extra_dimensions_value);

    ExpressionView* type = nullptr;
    ExpressionListView const* dimensions = nullptr;
    ExpressionView* initializer = nullptr;
    std::int32_t extra_dimensions = 0;

    bool check_rvalue(Compiler* compiler) override;
    bool requires_this() const override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;
};
}
