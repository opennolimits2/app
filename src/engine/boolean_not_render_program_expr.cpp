#include "engine/boolean_not_render_program_expr.hpp"

#include "engine/render_program_expression.hpp"
#include "engine/state_expr.hpp"

#include <string>

namespace engine {
void BooleanNotRenderProgramExpr::collect_flags(RenderTargetAttachmentBit& required, RenderTargetAttachmentBit& excluded) const {
    operand->collect_flags(excluded, required);
}

std::string BooleanNotRenderProgramExpr::name() const {
    std::string result = "!";
    auto operand_name = operand->name();
    result.append(operand_name.data(), operand_name.size());
    return result;
}
}
