#include "nolimits/final_render_footer_instanced.hpp"

#include "engine/program_environment.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_footer.hpp"
#include "nolimits/final_render_footer_instanced_data.hpp"
#include "nolimits/final_render_level_of_detail.hpp"
#include "nolimits/final_render_moveable_universal_lod_object3.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/various_types.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <utility>

namespace nolimits {
FinalRenderFooterInstanced::~FinalRenderFooterInstanced() {
    auto& registry = final_render_footer_instanced_data();
    auto const position = std::find(registry.begin(), registry.end(), data);
    data.reset();
    if (position != registry.end() && position->use_count() == 1) {
        registry.erase(position);
    }
}

FinalRenderFooterInstanced::FinalRenderFooterInstanced(std::shared_ptr<FinalRenderFooterInstancedData> new_data) : data(std::move(new_data)) {}

std::int32_t FinalRenderFooterInstanced::select_level_of_detail(engine::ViewState const& view) const {
    if (levels[0].elements == nullptr) {
        return -1;
    }
    auto const squared_distance = bounding_box.squared_distance_to(view.level_of_detail_position);
    auto const distance = view.level_of_detail_distance_scale * squared_distance + view.level_of_detail_distance_bias;
    if (distance < levels[0].squared_visible_distance) {
        return 0;
    }
    if (levels[1].elements == nullptr) {
        return -1;
    }
    if (distance < levels[1].squared_visible_distance) {
        return 1;
    }
    if (levels[2].elements == nullptr) {
        return -1;
    }
    if (distance < levels[2].squared_visible_distance) {
        return 2;
    }
    return -1;
}

void FinalRenderFooterInstanced::render(engine::ViewState const* view, std::int32_t level_of_detail) {
    levels.data()[level_of_detail].elements->render_moveable(this, *view);
}
}
