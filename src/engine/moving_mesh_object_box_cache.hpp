#pragma once

#include "engine/oriented_bounding_box.hpp"
#include "engine/ref_object.hpp"

#include <vector>

namespace engine {

struct MeshBase;

struct MovingMeshObjectBoxCache : RefObject {
    ~MovingMeshObjectBoxCache() override;

    std::vector<OrientedBoundingBox> boxes;
    double start_time;
    double end_time;

    void build(MeshBase* mesh);
};

}
