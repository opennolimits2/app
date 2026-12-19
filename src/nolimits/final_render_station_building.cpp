#include "nolimits/final_render_station_building.hpp"

#include "engine/game_object.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_station_floor.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint32_t STATIC_RENDER_LAYERS = 0x10000;
constexpr std::int32_t no_kind = 0;
}

FinalRenderStorageBuilding::FinalRenderStorageBuilding() = default;

void FinalRenderStorageBuilding::on_inserted_into_octree(engine::Octree* octree) {
    GameObject::on_inserted_into_octree(octree);
    if (!occluders.meshes.empty()) {
        occluders.register_object(this);
    }
}

void FinalRenderStorageBuilding::on_removed_from_octree(engine::Octree* octree) {
    GameObject::on_removed_from_octree(octree);
    if (!occluders.meshes.empty()) {
        occluders.unregister_object(this);
    }
}

engine::IntrusivePointer<engine::Entity> build_station_floor_entity(engine::JobState* job_state, CoasterIntern* intern, PathTable* table,
                                                            CoasterStyleSettings* settings, NLSection* section, StationPair* pair) {
    auto* const floor = new FinalRenderStationFloor();
    engine::IntrusivePointer<engine::Entity> entity{floor};
    floor->element.build_station_floor_mesh(job_state, intern, table, ModelColorDetail::full, settings, section, true, pair, &floor->occluders, 0, true);
    floor->build_instanced_model_from_element(job_state);
    floor->set_render_layers(STATIC_RENDER_LAYERS);
    std::int32_t const occluder_value = static_cast<std::int32_t>(STATIC_RENDER_LAYERS);
    floor->occluders.set_view_mask(occluder_value);
    return entity;
}

engine::IntrusivePointer<engine::Entity> build_station_roof_entity(engine::JobState* job_state, CoasterIntern* intern, PathTable* table,
                                                           CoasterStyleSettings* settings, NLSection* section, StationPair* pair) {
    auto* const roof = new FinalRenderStationRoof;
    engine::IntrusivePointer<engine::Entity> entity{roof};
    build_station_roof_mesh(&roof->element, job_state, intern, table, no_kind, settings, section, false, pair);
    roof->build_instanced_model_from_element(job_state);
    roof->set_render_layers(STATIC_RENDER_LAYERS);
    return entity;
}

engine::IntrusivePointer<engine::Entity> build_storage_building_entity(engine::JobState* job_state, CoasterIntern* intern, PathTable* table,
                                                               CoasterStyleSettings* settings, BuildingGroup* group) {
    auto* const building = new FinalRenderStorageBuilding();
    engine::IntrusivePointer<engine::Entity> entity{building};
    build_storage_building_mesh(&building->occluders, job_state, intern, table, no_kind, settings, nullptr, group);
    building->build_instanced_model_from_element(job_state);
    building->set_render_layers(STATIC_RENDER_LAYERS);
    std::int32_t const occluder_value = static_cast<std::int32_t>(STATIC_RENDER_LAYERS);
    building->occluders.set_view_mask(occluder_value);
    return entity;
}

FinalRenderStorageBuilding::~FinalRenderStorageBuilding() = default;
}
