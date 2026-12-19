#include "nolimits/final_render_steel_catwalk_moveable.hpp"

#include "engine/allege.hpp"
#include "engine/game_object.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_moveable_lod_object2_create_interface.hpp"
#include "nolimits/final_render_moveable_object.hpp"
#include "nolimits/final_render_static_lod_object2_create_interface.hpp"
#include "nolimits/final_render_steel_catwalk_static.hpp"
#include "nolimits/steel_catwalk.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace nolimits {
namespace {
constexpr auto NEAR_SQUARED_VISIBLE_DISTANCE = 1600.0f;
constexpr std::int32_t NEAR_ATTACH_LEVEL = 0;
constexpr std::int32_t FAR_ATTACH_LEVEL = 1;
constexpr std::uint32_t CATWALK_RENDER_LAYERS = 0x10000;
}

void FinalRenderSteelCatwalkStatic::build(engine::JobState* job_state, SteelCatwalkSurface surface, PathTable* table, CoasterStyleSettings* settings,
                                            std::vector<SegmentQuad>* quads, std::uint32_t first_color, std::uint32_t second_color, bool reflective,
                                            bool builds_occluder) {
    ASSERT(level_of_detail_count < 2);
    auto index = level_of_detail_count;
    level_of_detail_distances[static_cast<std::size_t>(index)] = NEAR_SQUARED_VISIBLE_DISTANCE;
    level_of_detail_count = static_cast<std::int8_t>(index + 1);
    elements[static_cast<std::size_t>(index)].build_steel_catwalk_element(job_state, surface, table, ModelColorDetail::full, settings, quads, first_color,
                                second_color, reflective, true, builds_occluder ? &occluder_mesh_list : nullptr, NEAR_ATTACH_LEVEL, true);
    ASSERT(level_of_detail_count < 2);
    index = level_of_detail_count;
    level_of_detail_distances[static_cast<std::size_t>(index)] = std::numeric_limits<float>::max();
    level_of_detail_count = static_cast<std::int8_t>(index + 1);
    elements[static_cast<std::size_t>(index)].build_steel_catwalk_element(job_state, surface, table, ModelColorDetail::flat_color, settings, quads, first_color,
                                second_color, reflective, false, nullptr, FAR_ATTACH_LEVEL, true);
    {
        FinalRenderStaticLODObject2CreateInterface create_interface(this);
        apply_instanced_model(job_state, &create_interface);
    }
    set_render_layers(CATWALK_RENDER_LAYERS);
    std::int32_t const view_mask = static_cast<std::int32_t>(CATWALK_RENDER_LAYERS);
    occluder_mesh_list.set_view_mask(view_mask);
}

void FinalRenderSteelCatwalkMoveable::build(engine::JobState* job_state, SteelCatwalkSurface surface, PathTable* table, CoasterStyleSettings* settings,
                                              std::vector<SegmentQuad>* quads, std::uint32_t first_color, std::uint32_t second_color, bool reflective,
                                              bool builds_occluder) {
    ASSERT(level_of_detail_count < 2);
    auto index = level_of_detail_count;
    level_of_detail_distances[static_cast<std::size_t>(index)] = NEAR_SQUARED_VISIBLE_DISTANCE;
    level_of_detail_count = static_cast<std::int8_t>(index + 1);
    elements[static_cast<std::size_t>(index)].build_steel_catwalk_element(job_state, surface, table, ModelColorDetail::full, settings, quads, first_color,
                                second_color, reflective, true, builds_occluder ? &occluder_mesh_list : nullptr, NEAR_ATTACH_LEVEL, false);
    ASSERT(level_of_detail_count < 2);
    index = level_of_detail_count;
    level_of_detail_distances[static_cast<std::size_t>(index)] = std::numeric_limits<float>::max();
    level_of_detail_count = static_cast<std::int8_t>(index + 1);
    elements[static_cast<std::size_t>(index)].build_steel_catwalk_element(job_state, surface, table, ModelColorDetail::flat_color, settings, quads, first_color,
                                second_color, reflective, false, nullptr, FAR_ATTACH_LEVEL, false);
    {
        FinalRenderMoveableLODObject2CreateInterface create_interface(this);
        build_and_apply_instanced_model(job_state, &create_interface);
    }
    set_render_layers(CATWALK_RENDER_LAYERS);
    std::int32_t const view_mask = static_cast<std::int32_t>(CATWALK_RENDER_LAYERS);
    occluder_mesh_list.set_view_mask(view_mask);
}

engine::IntrusivePointer<engine::Entity> create_steel_catwalk_static(engine::JobState* job_state, SteelCatwalkSurface surface, PathTable* table,
                                                             CoasterStyleSettings* settings, std::vector<SegmentQuad>* quads, std::uint32_t first_color,
                                                             std::uint32_t second_color, bool reflective, bool builds_occluder) {
    auto* const catwalk = new FinalRenderSteelCatwalkStatic();
    engine::IntrusivePointer<engine::Entity> created{catwalk};
    catwalk->build(job_state, surface, table, settings, quads, first_color, second_color, reflective, builds_occluder);
    return created;
}

engine::IntrusivePointer<engine::Entity> create_steel_catwalk_moveable(engine::JobState* job_state, SteelCatwalkSurface surface, PathTable* table,
                                                               CoasterStyleSettings* settings, std::vector<SegmentQuad>* quads, std::uint32_t first_color,
                                                               std::uint32_t second_color, bool reflective, bool builds_occluder) {
    auto* const catwalk = new FinalRenderSteelCatwalkMoveable();
    engine::IntrusivePointer<engine::Entity> created{catwalk};
    catwalk->build(job_state, surface, table, settings, quads, first_color, second_color, reflective, builds_occluder);
    catwalk->update_hierarchy(false, false, 0);
    return created;
}
}
