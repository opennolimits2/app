#include "nolimits/support_footer_description.hpp"

#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/support_footer_build.hpp"

namespace nolimits {
void SupportFooterDescription::initialize_defaults() {
    level_of_detail = 0;
    type = FooterType::steel_box;
    width = 1.0f;
    height = 0.0f;
    connection_style = FooterConnectionStyle::simple;
    has_mount = false;
    has_bolt_ring = false;
    has_detailed_beam = false;
    model_color_detail = ModelColorDetail::flat_color;
    mount_offset = 0.0f;
    beam_size = 0.0f;
    beam_rectangular = false;
    applies_instancing_flags = false;
    has_secondary_mesh = false;
    cached = false;
    color.color = -1;
    color.wear_type = WearType::middle;
    color.tinted = false;
}
}
