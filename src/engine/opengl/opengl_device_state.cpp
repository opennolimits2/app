#include "engine/light_group.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/render_target_attachment_bit.hpp"

#include <cstddef>

namespace engine::opengl {

void update_light_state_bits() {
    auto const& counts = active_light_counts;
    auto const point = counts[static_cast<std::size_t>(LightGroup::point)] > 0;
    auto const spot_shadow = counts[static_cast<std::size_t>(LightGroup::spot_shadow)] > 0;
    auto const spot_cookie = counts[static_cast<std::size_t>(LightGroup::spot_cookie)] > 0;
    auto const spot_shadow_cookie = counts[static_cast<std::size_t>(LightGroup::spot_shadow_cookie)] > 0;
    auto bits = render_target_attachment_bits & ~light_attachment_bits;
    bits = with_flag(bits, RenderTargetAttachmentBit::point_light, point);
    bits = with_flag(bits, RenderTargetAttachmentBit::spot_shadow_light, spot_shadow);
    bits = with_flag(bits, RenderTargetAttachmentBit::spot_cookie_light, spot_cookie);
    bits = with_flag(bits, RenderTargetAttachmentBit::spot_shadow_cookie_light, spot_shadow_cookie);
    bits = with_flag(bits, RenderTargetAttachmentBit::any_light, point || spot_cookie || spot_shadow || spot_shadow_cookie);
    render_target_attachment_bits = bits;
}

}
