#include "engine/boolean_and_render_program_expr.hpp"

#include "engine/render_program_expression.hpp"
#include "engine/state_expr.hpp"

#include <string>

namespace engine {
void BooleanAndRenderProgramExpr::collect_flags(RenderTargetAttachmentBit& required, RenderTargetAttachmentBit& excluded) const {
    left->collect_flags(required, excluded);
    right->collect_flags(required, excluded);
}

std::string BooleanAndRenderProgramExpr::name() const {
    auto result = left->name();
    result += " && ";
    auto right_name = right->name();
    result.append(right_name.data(), right_name.size());
    return result;
}
}
