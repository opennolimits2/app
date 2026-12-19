#include "nolimits/creation_vertex.hpp"

#include "engine/vector.hpp"

namespace nolimits {
void CreationVertex::copy_tangent_space(CreationVertex const& source) {
    vertex.normal = source.vertex.normal;
    tangent = source.tangent;
    binormal = source.binormal;
}
}
