#include "engine/ground_fog_render_program_expr.hpp"

#include "engine/render_program_expression.hpp"

#include <string>

namespace engine {
void GroundFogRenderProgramExpr::collect_flags(RenderTargetAttachmentBit& required, RenderTargetAttachmentBit&) const {
    required |= RenderTargetAttachmentBit::ground_fog;
}

std::string GroundFogRenderProgramExpr::name() const {
    return "groundfog";
}
}
