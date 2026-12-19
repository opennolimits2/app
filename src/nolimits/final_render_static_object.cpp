#include "nolimits/final_render_static_object.hpp"

#include "engine/allege.hpp"
#include "nolimits/final_render_anti_rollback.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_chain.hpp"
#include "nolimits/final_render_rail_support_connector.hpp"
#include "nolimits/final_render_static_lod_object2.hpp"
#include "nolimits/final_render_static_lod_object2_create_interface.hpp"
#include "nolimits/final_render_static_single_object.hpp"
#include "nolimits/final_render_support_tube.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/track_style.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>

namespace nolimits {
namespace {
constexpr std::uint32_t STATIC_RENDER_LAYERS = 0x10000;
}

void FinalRenderAntiRollback::build(engine::JobState* context, PathTable* table, NLCoaster* coaster, Track const* track, NLSection const* section,
                                      double from_distance, double to_distance, CoasterStyleSettings* settings, bool overridden,
                                      ChainParameters const* chain_parameters) {
    ASSERT(level_of_detail_count < 2);
    auto index = level_of_detail_count;
    level_of_detail_distances[static_cast<std::size_t>(index)] = 625.0f;
    level_of_detail_count = static_cast<std::int8_t>(index + 1);
    elements[static_cast<std::size_t>(index)].build_antiroll_element(context, table, ModelColorDetail::full, coaster, track, section, settings, from_distance, to_distance,
                           overridden, chain_parameters, 0, true);
    ASSERT(level_of_detail_count < 2);
    index = level_of_detail_count;
    level_of_detail_distances[static_cast<std::size_t>(index)] = std::numeric_limits<float>::max();
    level_of_detail_count = static_cast<std::int8_t>(index + 1);
    elements[static_cast<std::size_t>(index)].build_antiroll_element(context, table, ModelColorDetail::without_color_map, coaster, track, section, settings, from_distance, to_distance,
                           overridden, chain_parameters, 1, true);
    {
        FinalRenderStaticLODObject2CreateInterface create_interface(this);
        apply_instanced_model(context, &create_interface);
    }
    set_render_layers(STATIC_RENDER_LAYERS);
}

engine::IntrusivePointer<engine::Entity> create_rail_support_connector(engine::JobState* job_state, PathTable* table, NLCoaster* coaster,
                                                               CoasterStyleSettings* style, RailConnectorPlacement* placement,
                                                               SupportNodeMainBeam* main_beam, std::uint32_t const* flags, bool has_sky_light_factor,
                                                               bool unpainted_metal, float sky_light_factor) {
    auto* const connector = new FinalRenderRailSupportConnector;
    engine::IntrusivePointer<engine::Entity> entity{connector};
    auto const flags_copy = *flags;
    connector->build(job_state, table, coaster, style, placement, main_beam, &flags_copy, has_sky_light_factor, unpainted_metal, sky_light_factor);
    return entity;
}

engine::IntrusivePointer<engine::Entity> build_chain_entity(engine::JobState* job_state, PathTable* table, NLCoaster* coaster, Track const* track,
                                                    NLSection const* section, ChainDevice*, WearType, ChainParameters const* chain_parameters) {
    auto* const chain = new FinalRenderChain(chain_parameters);
    engine::IntrusivePointer<engine::Entity> entity{chain};
    chain->element.build_chain_element(job_state, table, coaster, track, section, 0, chain_parameters, true);
    chain->build_instanced_model_from_element(job_state);
    chain->set_render_layers(STATIC_RENDER_LAYERS);
    return entity;
}

engine::IntrusivePointer<engine::Entity> build_antiroll_entity(engine::JobState* job_state, PathTable* table, NLCoaster* coaster, Track const* track,
                                                       NLSection const* section, CoasterStyleSettings* settings, bool overridden,
                                                       ChainParameters const* chain_parameters, double from_distance, double to_distance) {
    auto* const anti_rollback = new FinalRenderAntiRollback;
    engine::IntrusivePointer<engine::Entity> entity{anti_rollback};
    anti_rollback->build(job_state, table, coaster, track, section, from_distance, to_distance, settings, overridden, chain_parameters);
    return entity;
}

engine::IntrusivePointer<engine::Entity> build_base_plate_entity(engine::JobState* job_state, PathTable* table, NLCoaster* coaster, Track const* track,
                                                         CoasterStyleSettings* settings, bool overridden, ChainParameters const* chain_parameters,
                                                         double from_distance, double to_distance) {
    auto* const plate = new FinalRenderChainAndARBBasePlate;
    engine::IntrusivePointer<engine::Entity> entity{plate};
    plate->element.build_base_plate_element(job_state, table, ModelColorDetail::full, coaster, track, settings, overridden, from_distance, to_distance,
                                            chain_parameters, true);
    plate->build_instanced_model_from_element(job_state);
    plate->set_render_layers(STATIC_RENDER_LAYERS);
    return entity;
}
}
