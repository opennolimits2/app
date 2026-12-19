#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/final_render_static_object.hpp"

namespace nolimits {
struct StationMeshPair {
    engine::IntrusivePointer<CreationMesh> first;
    engine::IntrusivePointer<CreationMesh> second;

    StationMeshPair(CreationMesh* first_mesh, CreationMesh* second_mesh);
    StationMeshPair(StationMeshPair const& other);
    StationMeshPair& operator=(StationMeshPair const&) = delete;
    ~StationMeshPair();
};
}
