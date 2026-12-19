#pragma once

#include "engine/collada/animation_conversion.hpp"
#include "engine/collada/document.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/model.hpp"
#include "engine/ref_object.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace engine::collada {
struct ConvertedGeometry : RefObject {
    ~ConvertedGeometry() override;

    IntrusivePointer<StandardMesh> mesh;
    std::map<std::uint32_t, std::vector<std::uint32_t>> vertex_sets;

    void assign_weights(VertexWeights const& weights, std::vector<double> const& weight_values, std::size_t joint_count, std::int32_t source_vertices,
                        VertexSkinning* skinning) const;
};
}
