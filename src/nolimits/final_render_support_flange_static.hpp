#pragma once

#include "engine/matrix.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_level_of_detail.hpp"
#include "nolimits/final_render_static_lod_object2.hpp"
#include "nolimits/support_footer.hpp"

#include <cstdint>

namespace nolimits {
struct FinalRenderSupportFlangeStatic : FinalRenderStaticLODObject2 {
    void build_flange(engine::JobState* job_state, GameObjectRegistrationTarget* target, PathTable* table, SupportFooterColor const* color, bool profile_beam,
                      engine::Matrix4x3rm<float> const* frame, bool position_flag, float width, float height, float sky_light_factor, bool before_end,
                      std::uint32_t const* layers);
};
}
