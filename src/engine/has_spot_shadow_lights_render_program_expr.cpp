#include "engine/has_spot_shadow_lights_render_program_expr.hpp"

#include "engine/render_program_expression.hpp"

#include <string>

namespace engine {
void HasSpotShadowLightsRenderProgramExpr::collect_flags(RenderTargetAttachmentBit& required, RenderTargetAttachmentBit&) const {
    required |= RenderTargetAttachmentBit::spot_shadow_light;
}

std::string HasSpotShadowLightsRenderProgramExpr::name() const {
    return "hasSpotShadowLights";
}
}
