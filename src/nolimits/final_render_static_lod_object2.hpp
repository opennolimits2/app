#pragma once

#include "engine/game_object.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_static_game_object.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct FinalRenderStaticLODObject2 : FinalRenderStaticGameObject {
    FinalRenderStaticLODObject2();
    ~FinalRenderStaticLODObject2() override;
    std::int32_t select_level_of_detail(engine::ViewState const& view) const override;
    void render(engine::ViewState const* view, std::int32_t level_of_detail) override;

    std::int8_t level_of_detail_count;
    std::array<float, 2> level_of_detail_distances;
    std::array<NLFinalRenderElement, 2> elements;
};
}
