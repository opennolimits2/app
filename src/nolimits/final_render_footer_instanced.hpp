#pragma once

#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_footer_instanced_data.hpp"
#include "nolimits/final_render_moveable_universal_lod_object3.hpp"
#include "nolimits/support_footer_description.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
struct FinalRenderFooterInstanced : FinalRenderMoveableUniversalLODObject3 {
    explicit FinalRenderFooterInstanced(std::shared_ptr<FinalRenderFooterInstancedData> new_data);
    ~FinalRenderFooterInstanced() override;
    std::int32_t select_level_of_detail(engine::ViewState const& view) const override;
    void render(engine::ViewState const* view, std::int32_t level_of_detail) override;

    std::shared_ptr<FinalRenderFooterInstancedData> data;
};
}
