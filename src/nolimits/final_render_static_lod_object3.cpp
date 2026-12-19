#include "nolimits/final_render_static_lod_object3.hpp"

#include "engine/program_environment.hpp"
#include "nolimits/final_render_catwalk_support.hpp"
#include "nolimits/final_render_segment.hpp"

#include <cstdint>

namespace nolimits {
FinalRenderStaticLODObject3::FinalRenderStaticLODObject3() {
    level_of_detail_count = 0;
}

FinalRenderStaticLODObject3::~FinalRenderStaticLODObject3() = default;

void FinalRenderStaticLODObject3::render(engine::ViewState const* view, std::int32_t level_of_detail) {
    elements.data()[level_of_detail].render_static(this, *view);
}
}
