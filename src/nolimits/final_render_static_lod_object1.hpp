#pragma once

#include "engine/game_object.hpp"
#include "engine/view_state.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_static_game_object.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct FinalRenderStaticLODObject1 : FinalRenderStaticGameObject {
    FinalRenderStaticLODObject1();
    ~FinalRenderStaticLODObject1() override;
    std::int32_t select_level_of_detail(engine::ViewState const& view) const override;
    void render(engine::ViewState const* view, std::int32_t level_of_detail) override;

    std::int8_t level_of_detail_count;
    std::array<float, 1> level_of_detail_distances;
    std::array<NLFinalRenderElement, 1> elements;
};
}
