#pragma once

#include "engine/collada/animation_conversion.hpp"
#include "engine/collada/document.hpp"
#include "engine/collada/vertex_accumulator.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/model.hpp"
#include "engine/ref_object.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace engine::collada {
struct TriangleAccumulator {
    std::vector<StandardFace> entries;
    VertexAccumulator unique;
    std::vector<IntrusivePointer<RefObject>> materials;

    StandardFace& append_default_entry();
    IntrusivePointer<RefObject> material_for_symbol(std::string const& symbol);
    void repair_zero_normals();
};
}
