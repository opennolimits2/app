#pragma once

#include "engine/entity.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/occlusion_culling.hpp"
#include "nolimits/final_render_static_lod_object2.hpp"
#include "nolimits/final_render_static_single_object.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

struct JobState;
struct Octree;

}

namespace nolimits {

struct BuildingGroup;
struct CoasterStyleSettings;
struct CreationMeshBuilder;
struct CreationMesh;
struct NLCoaster;
struct CoasterIntern;
struct PathTable;
struct NLSection;
struct StationGatesDevice;
struct Park;
struct StationGateExtents;
struct StationLayout;
struct StationPair;
struct Supports;
struct Terrain;
struct WallGraph;
struct WallPieceIndices;

struct FinalRenderStationRoof : FinalRenderStaticSingleObject {};

struct FinalRenderStorageBuilding : FinalRenderStaticSingleObject {
    FinalRenderStorageBuilding();
    ~FinalRenderStorageBuilding() override;
    void on_inserted_into_octree(engine::Octree* octree) override;
    void on_removed_from_octree(engine::Octree* octree) override;

    engine::OccluderMeshList occluders;
};

void build_wall_piece(Terrain* terrain, engine::Vector3<float> const* origin, engine::Vector3<float> const* position, engine::Vector3<float> const* normal,
                      CreationMeshBuilder* builder, StationGateExtents* extents, WallGraph* graph, WallPieceIndices* result, float first_size,
                      float second_size);

void build_station_roof_mesh(NLFinalRenderElement* element, engine::JobState* job_state, CoasterIntern* intern, PathTable* table, std::int32_t kind,
                             CoasterStyleSettings* settings, NLSection* section, bool variant, StationPair* pair);

void build_storage_building_mesh(engine::OccluderMeshList* occluders, engine::JobState* job_state, CoasterIntern* intern, PathTable* table,
                                 std::int32_t kind, CoasterStyleSettings* settings, NLSection* section, BuildingGroup* group);

void build_row_separator_mesh(engine::JobState* job_state, PathTable* table, CreationMeshBuilder* builder, std::uint32_t color,
                              engine::Matrix4x3rm<float> const* frame, bool low_detail);

void build_row_separator_end_mesh(engine::JobState* job_state, CreationMeshBuilder* builder, PathTable* table, std::uint32_t color,
                                  engine::Matrix4x3rm<float> const* frame, bool low_detail, float width);

void build_station_control_panel(engine::JobState* job_state, NLSection* section, NLCoaster* coaster, CoasterIntern* intern,
                                       engine::Matrix4x3rm<float> const* frame, std::int32_t variant);

engine::IntrusivePointer<engine::Entity> build_station_floor_entity(engine::JobState* job_state, CoasterIntern* intern, PathTable* table,
                                                            CoasterStyleSettings* settings, NLSection* section, StationPair* pair);

engine::IntrusivePointer<engine::Entity> build_station_roof_entity(engine::JobState* job_state, CoasterIntern* intern, PathTable* table,
                                                           CoasterStyleSettings* settings, NLSection* section, StationPair* pair);

engine::IntrusivePointer<engine::Entity> build_storage_building_entity(engine::JobState* job_state, CoasterIntern* intern, PathTable* table,
                                                               CoasterStyleSettings* settings, BuildingGroup* group);

}
