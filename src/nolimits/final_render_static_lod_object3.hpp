#pragma once

#include "engine/entity_message_user_defined.hpp"
#include "engine/game_object_message.hpp"
#include "engine/view_state.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_static_game_object.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct FinalRenderStaticLODObject3 : FinalRenderStaticGameObject {
    FinalRenderStaticLODObject3();
    ~FinalRenderStaticLODObject3() override;
    std::int32_t select_level_of_detail(engine::ViewState const& view) const override;
    void render(engine::ViewState const* view, std::int32_t level_of_detail) override;
    void add_support_footer_level(float squared_visible_distance, engine::JobState* context, GameObjectRegistrationTarget* target, PathTable* table,
                                  SupportFooterDescription const* description, engine::Vector3<float> const* position, float rotation, float value);

    std::int8_t level_of_detail_count;
    std::array<float, 3> level_of_detail_distances;
    std::array<FinalRenderElement, 3> elements;
};
}
