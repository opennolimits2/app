#pragma once

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/track_slot_build.hpp"

namespace engine {

struct JobState;

}

namespace nolimits {

void compose_transform(engine::Matrix4x3rm<float>* transform, engine::Vector3<float> const* translation, engine::Vector3<float> const* rotation,
                       engine::Vector3<float> const* scale);

}
