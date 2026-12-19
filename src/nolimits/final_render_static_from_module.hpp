#pragma once

#include "engine/entity_message_user_defined.hpp"
#include "engine/game_object_message.hpp"
#include "engine/view_state.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_module_element.hpp"
#include "nolimits/final_render_static_game_object.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct FinalRenderModule;

struct FinalRenderStaticFromModule : FinalRenderStaticGameObject {
    FinalRenderStaticFromModule(engine::JobState* job_state, FinalRenderModule const* module, PathTable* table);
    ~FinalRenderStaticFromModule() override;
    std::int32_t select_level_of_detail(engine::ViewState const& view) const override;
    void render(engine::ViewState const* view, std::int32_t level_of_detail) override;

    std::int8_t level_of_detail_count;
    std::array<float, 4> level_of_detail_distances;
    std::array<FinalRenderModuleElement, 4> elements;
};
}
