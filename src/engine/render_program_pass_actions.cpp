#include "engine/ground_fog_render_program_expr.hpp"
#include "engine/has_additional_lights_render_program_expr.hpp"
#include "engine/has_point_spot_lights_render_program_expr.hpp"
#include "engine/has_spot_cookie_lights_render_program_expr.hpp"
#include "engine/has_spot_shadow_cookie_lights_render_program_expr.hpp"
#include "engine/has_spot_shadow_lights_render_program_expr.hpp"
#include "engine/material_shader.hpp"
#include "engine/render_program_parser.hpp"
#include "engine/shadow_render_program_expr.hpp"

#include <memory>

namespace engine {

template <typename Expression>
Expression* RenderProgramParser::create_plain_expression() {
    return add_intern_object(std::make_unique<Expression>());
}

renderprogramparser::StateExpr* RenderProgramParser::create_ground_fog_expression() {
    return create_plain_expression<GroundFogRenderProgramExpr>();
}

renderprogramparser::StateExpr* RenderProgramParser::create_shadow_expression() {
    return create_plain_expression<ShadowRenderProgramExpr>();
}

renderprogramparser::StateExpr* RenderProgramParser::create_has_point_spot_lights_expression() {
    return create_plain_expression<HasPointSpotLightsRenderProgramExpr>();
}

renderprogramparser::StateExpr* RenderProgramParser::create_has_spot_shadow_lights_expression() {
    return create_plain_expression<HasSpotShadowLightsRenderProgramExpr>();
}

renderprogramparser::StateExpr* RenderProgramParser::create_has_spot_cookie_lights_expression() {
    return create_plain_expression<HasSpotCookieLightsRenderProgramExpr>();
}

renderprogramparser::StateExpr* RenderProgramParser::create_has_spot_shadow_cookie_lights_expression() {
    return create_plain_expression<HasSpotShadowCookieLightsRenderProgramExpr>();
}

renderprogramparser::StateExpr* RenderProgramParser::create_has_additional_lights_expression() {
    return create_plain_expression<HasAdditionalLightsRenderProgramExpr>();
}

}
