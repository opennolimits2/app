#include "nolimits/final_render_moveable_lod_object2.hpp"

#include "engine/program_environment.hpp"
#include "nolimits/final_render_catwalk_support.hpp"
#include "nolimits/final_render_segment.hpp"

#include <cstdint>

namespace nolimits {
FinalRenderMoveableLODObject2::FinalRenderMoveableLODObject2() {
    level_of_detail_count = 0;
}

FinalRenderMoveableLODObject2::~FinalRenderMoveableLODObject2() = default;

void FinalRenderMoveableLODObject2::render(engine::ViewState const* view, std::int32_t level_of_detail) {
    elements.data()[level_of_detail].render_moveable(this, *view);
}
}
