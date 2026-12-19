#include "nolimits/final_render_bolt_or_nut.hpp"

#include "engine/program_environment.hpp"
#include "engine/render_submission.hpp"
#include "engine/render_view.hpp"
#include "nolimits/final_render_level_of_detail.hpp"
#include "nolimits/final_render_segment.hpp"

#include <cstdint>

namespace nolimits {
FinalRenderMoveableUniversalLODObject1::~FinalRenderMoveableUniversalLODObject1() = default;

std::int32_t FinalRenderMoveableUniversalLODObject1::select_level_of_detail(engine::ViewState const& view) const {
    if (levels[0].elements == nullptr) {
        return -1;
    }
    auto const squared_distance = bounding_box.squared_distance_to(view.level_of_detail_position);
    auto const distance = view.level_of_detail_distance_scale * squared_distance + view.level_of_detail_distance_bias;
    return distance < levels[0].squared_visible_distance ? 0 : -1;
}

void FinalRenderMoveableUniversalLODObject1::render(engine::ViewState const* view, std::int32_t level_of_detail) {
    auto& states = engine::current_render_objects;
    states[0] = this;
    states[1] = this;
    auto* const element = levels.data()[level_of_detail].elements;
    element->submit_render_list(*view);
    engine::finish_object_render();
}
}
