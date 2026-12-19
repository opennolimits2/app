#include "engine/renderer_shader_conversion.hpp"

#include "engine/material_shader.hpp"
#include "engine/shader_program.hpp"
#include "engine/universal_render_program.hpp"

#include <cstdint>

namespace engine {

bool RenderPassOptions::variant_allowed(RenderPassKind pass, std::uint32_t shadow_variant, std::uint32_t fog_variant, std::uint32_t light_variant,
                                        RenderPath program_render_path, std::uint32_t extended_options) const {
    auto const decal = program_render_path == RenderPath::diffuse_decal;
    if (decal && pass != RenderPassKind::forward) {
        return false;
    }
    if (pass == RenderPassKind::refraction_mark || pass == RenderPassKind::deferred) {
        return false;
    }
    if (pass == RenderPassKind::depth && depth_pass == 0) {
        return false;
    }
    if (pass != RenderPassKind::forward && shadow_variant != 0) {
        return false;
    }
    if ((shadows == 0 || decal) && shadow_variant != 0) {
        return false;
    }
    if (decal && fog_variant != 0) {
        return false;
    }
    auto const fog_only_default =
        fog == 0 || decal || pass < RenderPassKind::forward || pass > RenderPassKind::spot_shadow_cookie_light;
    if (fog_only_default ? fog_variant != 0 : fog_variant == 0) {
        return false;
    }
    if (decal && light_variant != 0) {
        return false;
    }
    if (pass != RenderPassKind::forward && light_variant != 0) {
        return false;
    }
    if ((extended_options & 0x1) != 0) {
        return pass == RenderPassKind::depth && shadow_variant == 0 && fog_variant == 0 && light_variant == 0;
    }
    if ((extended_options & 0x2) != 0) {
        return shadow_variant == 0 && pass <= RenderPassKind::shadow_map && fog_variant == 0 && light_variant == 0;
    }
    return true;
}

}
