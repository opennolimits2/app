#include "nolimits/final_render_model_flags.hpp"

#include "nolimits/final_render_bolt_or_nut.hpp"

namespace nolimits {
void FinalRenderModelFlags::apply_level_of_detail_flags(ModelColorDetail detail) {
    if (detail == ModelColorDetail::flat_color) {
        ties_without_color_map = true;
        ties_as_flat_color = true;
        return;
    }
    if (detail == ModelColorDetail::without_color_map) {
        ties_without_color_map = true;
    }
}
}
