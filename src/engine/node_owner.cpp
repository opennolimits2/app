#include "engine/node_owner.hpp"

#include "engine/standard_mesh.hpp"

namespace engine {
NodeOwner::NodeOwner() = default;

NodeOwner::~NodeOwner() = default;

void NodeOwner::set_detail_range(float minimum, float maximum) {
    minimum_distance = minimum;
    maximum_distance = maximum;
}

void NodeOwner::set_mesh(MeshBase* replacement) {
    if (replacement != mesh.get()) {
        mesh = IntrusivePointer<MeshBase>::retained(replacement);
    }
}
}
