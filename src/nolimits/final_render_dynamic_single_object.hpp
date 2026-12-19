#pragma once

#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_moveable_object.hpp"

#include <cstdint>

namespace nolimits {
struct FinalRenderDynamicSingleObject : FinalRenderMoveableObject {
    ~FinalRenderDynamicSingleObject() override;
    std::int32_t select_level_of_detail(engine::ViewState const& view) const override;
    void render(engine::ViewState const* view, std::int32_t level_of_detail) override;

    NLFinalRenderElement element;

    void build_instanced_model_from_element(engine::JobState* context);
};
}
