#include "nolimits/final_render_station_floor.hpp"

#include "engine/game_object.hpp"

namespace nolimits {
FinalRenderStationFloor::~FinalRenderStationFloor() = default;

FinalRenderStationFloor::FinalRenderStationFloor() = default;

void FinalRenderStationFloor::on_inserted_into_octree(engine::Octree* octree) {
    GameObject::on_inserted_into_octree(octree);
    if (!occluders.meshes.empty()) {
        occluders.register_object(this);
    }
}

void FinalRenderStationFloor::on_removed_from_octree(engine::Octree* octree) {
    GameObject::on_removed_from_octree(octree);
    if (!occluders.meshes.empty()) {
        occluders.unregister_object(this);
    }
}
}
