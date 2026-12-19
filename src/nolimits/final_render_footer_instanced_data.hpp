#pragma once

#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/support_footer_description.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct FinalRenderFooterInstancedData : FinalRenderMoveableInstancedLODElementData<3> {
    std::array<SupportFooterDescription, 3> descriptions;

    NLFinalRenderElement* element(std::int32_t index);
    void add_element(engine::JobState* context, GameObjectRegistrationTarget* target, PathTable* table, SupportFooterDescription const* description,
                     engine::Vector3<float> const* position, float rotation, float value);
};
}
