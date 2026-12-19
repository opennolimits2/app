#include "nolimits/final_render_static_single_object.hpp"

#include "engine/program_environment.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_catwalk_support.hpp"
#include "nolimits/final_render_level_of_detail.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/final_render_static_single_object_create_interface.hpp"
#include "nolimits/track_style.hpp"

#include <cstdint>

namespace nolimits {
FinalRenderStaticSingleObject::FinalRenderStaticSingleObject() = default;

FinalRenderStaticSingleObject::~FinalRenderStaticSingleObject() = default;

std::int32_t FinalRenderStaticSingleObject::select_level_of_detail(engine::ViewState const&) const {
    return 0;
}

void FinalRenderStaticSingleObject::render(engine::ViewState const* view, std::int32_t) {
    element.render_static(this, *view);
}

void FinalRenderStaticSingleObject::build_instanced_model_from_element(engine::JobState* context) {
    FinalRenderStaticSingleObjectCreateInterface create_interface(this);
    apply_instanced_model(context, &create_interface);
}
}
