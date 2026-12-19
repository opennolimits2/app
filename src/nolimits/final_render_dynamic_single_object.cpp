#include "nolimits/final_render_dynamic_single_object.hpp"

#include "engine/program_environment.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_dynamic_single_object_create_interface.hpp"
#include "nolimits/final_render_level_of_detail.hpp"
#include "nolimits/final_render_moveable_object.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>

namespace nolimits {
FinalRenderDynamicSingleObject::~FinalRenderDynamicSingleObject() = default;

std::int32_t FinalRenderDynamicSingleObject::select_level_of_detail(engine::ViewState const&) const {
    return 0;
}

void FinalRenderDynamicSingleObject::build_instanced_model_from_element(engine::JobState* context) {
    FinalRenderDynamicSingleObjectCreateInterface create_interface(this);
    build_and_apply_instanced_model(context, &create_interface);
}

void FinalRenderDynamicSingleObject::render(engine::ViewState const* view, std::int32_t) {
    element.render_moveable(this, *view);
}
}
