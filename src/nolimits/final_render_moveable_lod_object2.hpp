#pragma once

#include "engine/entity_message_user_defined.hpp"
#include "engine/game_object_message.hpp"
#include "engine/view_state.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_moveable_object.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct FinalRenderMoveableLODObject2 : FinalRenderMoveableObject {
    FinalRenderMoveableLODObject2();
    ~FinalRenderMoveableLODObject2() override;
    std::int32_t select_level_of_detail(engine::ViewState const& view) const override;
    void render(engine::ViewState const* view, std::int32_t level_of_detail) override;

    std::int8_t level_of_detail_count;
    std::array<float, 2> level_of_detail_distances;
    std::array<FinalRenderElement, 2> elements;
};
}
