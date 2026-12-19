#include "engine/has_point_spot_lights_render_program_expr.hpp"

#include "engine/render_program_expression.hpp"

#include <string>

namespace engine {
void HasPointSpotLightsRenderProgramExpr::collect_flags(RenderTargetAttachmentBit& required, RenderTargetAttachmentBit&) const {
    required |= RenderTargetAttachmentBit::point_light;
}

std::string HasPointSpotLightsRenderProgramExpr::name() const {
    return "hasPointSpotLights";
}
}
