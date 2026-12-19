#pragma once

#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_moveable_object.hpp"

#include <array>

namespace nolimits {
struct FinalRenderMoveableUniversalLODObject3 : FinalRenderMoveableObject {
    ~FinalRenderMoveableUniversalLODObject3() override;

    std::array<FinalRenderUniversalLevelOfDetail, 3> levels;
};
}
