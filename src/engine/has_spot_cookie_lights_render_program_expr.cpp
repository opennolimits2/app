#include "engine/has_spot_cookie_lights_render_program_expr.hpp"

#include "engine/render_program_expression.hpp"

#include <string>

namespace engine {
void HasSpotCookieLightsRenderProgramExpr::collect_flags(RenderTargetAttachmentBit& required, RenderTargetAttachmentBit&) const {
    required |= RenderTargetAttachmentBit::spot_cookie_light;
}

std::string HasSpotCookieLightsRenderProgramExpr::name() const {
    return "hasSpotCookieLights";
}
}
