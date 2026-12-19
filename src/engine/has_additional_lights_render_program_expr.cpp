#include "engine/has_additional_lights_render_program_expr.hpp"

#include "engine/render_program_expression.hpp"

#include <string>

namespace engine {
void HasAdditionalLightsRenderProgramExpr::collect_flags(RenderTargetAttachmentBit& required, RenderTargetAttachmentBit&) const {
    required |= RenderTargetAttachmentBit::any_light;
}

std::string HasAdditionalLightsRenderProgramExpr::name() const {
    return "hasAdditionalLights";
}
}
