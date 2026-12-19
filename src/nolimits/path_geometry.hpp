#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/path_curb_segment.hpp"
#include "nolimits/path_data.hpp"
#include "nolimits/path_outline_vertex.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace nolimits {

void add_outline_vertex(std::vector<PathOutlineVertex>* vertices, engine::Vector3<float> const* position, engine::Vector3<float> const* normal,
                        float scale);
void add_outline_vertex_at(std::vector<PathOutlineVertex>* vertices, engine::Vector3<float> const* position, engine::Vector3<float> const* normal);
void add_path_cap(CreationMeshBuilder* builder, engine::Vector3<double> const* centre, engine::Vector3<double> const* direction,
                  std::array<float, 2> const* texture_scale, std::array<std::int32_t, 6>* indices, std::vector<PathOutlineVertex>* outline,
                  std::vector<PathOutlineVertex>* opposite_outline, double length, double width);
void add_cap_faces(CreationMeshBuilder* builder, engine::RefObject* face_material, engine::RefObject* quad_material,
                   std::array<std::int32_t, 6> const* first_indices, std::array<std::int32_t, 6> const* second_indices, bool skip_quads);

}
