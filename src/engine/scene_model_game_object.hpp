#pragma once

#include "engine/matrix.hpp"
#include "engine/shader_flag.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {

struct JobState;
struct MeshBase;
struct Model;
struct NodeCache;
struct RenderObject;

void compute_mesh_world_transform(bool without_node_transform, Model* model, MeshBase* mesh, NodeCache* cache, Matrix4x3rm<float> const* parent_transform,
                                  Matrix4x3rm<float>* transform);

}
