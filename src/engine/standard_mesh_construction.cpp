#include "engine/standard_mesh.hpp"

namespace engine {

IntrusivePointer<StandardMesh> create_standard_mesh() {
    return IntrusivePointer<StandardMesh>(new StandardMesh());
}
}
