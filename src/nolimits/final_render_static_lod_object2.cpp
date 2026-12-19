#include "nolimits/final_render_static_lod_object2.hpp"

#include "engine/program_environment.hpp"
#include "nolimits/final_render_catwalk_support.hpp"
#include "nolimits/final_render_level_of_detail.hpp"
#include "nolimits/final_render_segment.hpp"

#include <cstdint>

namespace nolimits {
FinalRenderStaticLODObject2::FinalRenderStaticLODObject2() {
    level_of_detail_count = 0;
}

FinalRenderStaticLODObject2::~FinalRenderStaticLODObject2() = default;

void FinalRenderStaticLODObject2::render(engine::ViewState const* view, std::int32_t level_of_detail) {
    elements.data()[level_of_detail].render_static(this, *view);
}
}
