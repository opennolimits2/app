#include "engine/has_spot_shadow_cookie_lights_render_program_expr.hpp"

#include "engine/render_program_expression.hpp"

#include <string>

namespace engine {
void HasSpotShadowCookieLightsRenderProgramExpr::collect_flags(RenderTargetAttachmentBit& required, RenderTargetAttachmentBit&) const {
    required |= RenderTargetAttachmentBit::spot_shadow_cookie_light;
}

std::string HasSpotShadowCookieLightsRenderProgramExpr::name() const {
    return "hasSpotShadowCookieLights";
}
}
