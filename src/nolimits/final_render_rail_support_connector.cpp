#include "nolimits/final_render_rail_support_connector.hpp"

#include "engine/allege.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_static_lod_object2.hpp"
#include "nolimits/final_render_static_lod_object2_create_interface.hpp"
#include "nolimits/final_render_support_tube.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/track_style.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>

namespace nolimits {
void FinalRenderRailSupportConnector::build(engine::JobState* context, PathTable* table, NLCoaster* coaster, CoasterStyleSettings* style,
                                              RailConnectorPlacement* placement, SupportNodeMainBeam* main_beam, std::uint32_t const* flags,
                                              bool has_sky_light_factor, bool unpainted_metal, float sky_light_factor) {
    ASSERT(level_of_detail_count < 2);
    auto index = level_of_detail_count;
    level_of_detail_distances[static_cast<std::size_t>(index)] = 1600.0f;
    level_of_detail_count = static_cast<std::int8_t>(index + 1);
    elements[static_cast<std::size_t>(index)].build_rail_support_connector_element(context, table, coaster, ModelColorDetail::full, style,
                                         placement, main_beam, sky_light_factor, true, true, false, 0, true, unpainted_metal);
    ASSERT(level_of_detail_count < 2);
    index = level_of_detail_count;
    level_of_detail_distances[static_cast<std::size_t>(index)] = std::numeric_limits<float>::max();
    level_of_detail_count = static_cast<std::int8_t>(index + 1);
    elements[static_cast<std::size_t>(index)].build_rail_support_connector_element(context, table, coaster,
                                         unpainted_metal ? ModelColorDetail::without_color_map : ModelColorDetail::flat_color, style, placement, main_beam, sky_light_factor, false, false,
                                         false, 1, true, unpainted_metal);
    {
        FinalRenderStaticLODObject2CreateInterface create_interface(this);
        apply_instanced_model(context, &create_interface);
    }
    set_render_layers(*flags);
    if (has_sky_light_factor) {
        engine::set_sky_light_factor_recursively(this, sky_light_factor);
    }
}
}
