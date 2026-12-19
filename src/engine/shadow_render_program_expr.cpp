#include "engine/shadow_render_program_expr.hpp"

#include "engine/render_program_expression.hpp"

#include <string>

namespace engine {
void ShadowRenderProgramExpr::collect_flags(RenderTargetAttachmentBit& required, RenderTargetAttachmentBit&) const {
    required |= RenderTargetAttachmentBit::sun_shadows;
}

std::string ShadowRenderProgramExpr::name() const {
    return "shadow";
}
}
