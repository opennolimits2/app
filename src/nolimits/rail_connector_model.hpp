#pragma once

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/rail_connector_clamp.hpp"
#include "engine/linear_algebra.hpp"

#include <cstdint>

namespace nolimits {

struct CreationMeshBuilder;
struct PathTable;


void build_rail_connector_model(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* table,
                                engine::FilePath* model_path, engine::Matrix4x3rm<float> const* matrix, float sky_light_factor, bool near_detail,
                                bool unpainted_metal);

inline void place_frame(engine::Matrix4x3rm<float>& frame, engine::Vector3<float> const& position, bool half_turn) {
    frame.translate_locally(position.x, position.y, position.z);
    if (half_turn) {
        frame.rotate_locally_around_z(3.1415927f);
    }
}

}
