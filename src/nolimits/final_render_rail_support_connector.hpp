#pragma once

#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_static_lod_object2.hpp"

#include <cstdint>

namespace nolimits {
struct FinalRenderRailSupportConnector : FinalRenderStaticLODObject2 {
    void build(engine::JobState* context, PathTable* table, NLCoaster* coaster, CoasterStyleSettings* style, RailConnectorPlacement* placement,
               SupportNodeMainBeam* main_beam, std::uint32_t const* flags, bool has_sky_light_factor, bool unpainted_metal, float sky_light_factor);
};
}
