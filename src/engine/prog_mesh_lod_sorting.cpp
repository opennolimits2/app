#include "engine/prog_mesh_lod_sorting.hpp"

#include "engine/prog_mesh_lod_settings.hpp"

namespace engine {
void ProgMeshLodSetting::store(double new_relative_collapse, double new_distance) {
    relative_collapse = new_relative_collapse;
    distance = new_distance;
    level = -1;
}
}
