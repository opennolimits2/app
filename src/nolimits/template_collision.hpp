#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/matrix.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"
#include "nolimits/bolt_instance.hpp"

#include <cstdint>
#include <map>
#include <vector>

namespace engine {
struct NodeCache;
}

namespace nolimits {
struct TemplateCollision {
    std::vector<BoltInstance> nodes;

    bool is_empty() const;
    void build_collision_nodes(engine::Model* model, bool remove_meshes);
    void collect_mesh(engine::Model* model, engine::NodeCache& cache, bool remove_meshes, std::int32_t index);

private:
    struct TriangleGroup {
        engine::Vector3<float> normal;
        std::vector<std::int32_t> vertices;

        void append_unique_vertex(std::int32_t value);
        void normalize();
    };

    void emit_collision_nodes(std::vector<TriangleGroup>& groups, engine::MeshBase* mesh, engine::Matrix4x3rm<float> const& matrix, bool is_nut);
};
}
