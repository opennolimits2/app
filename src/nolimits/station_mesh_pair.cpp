#include "nolimits/station_mesh_pair.hpp"

#include "nolimits/creation_mesh.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/section_device_meshes.hpp"

namespace nolimits {
StationMeshPair::StationMeshPair(CreationMesh* first_mesh, CreationMesh* second_mesh)
    : first(engine::IntrusivePointer<CreationMesh>::retained(first_mesh)), second(engine::IntrusivePointer<CreationMesh>::retained(second_mesh)) {
}

StationMeshPair::StationMeshPair(StationMeshPair const& other) = default;

StationMeshPair::~StationMeshPair() = default;
}
