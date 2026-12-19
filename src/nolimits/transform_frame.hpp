#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"

namespace nolimits {

void compose_transform_frame(engine::Vector3<double> const& rotation, engine::Vector3<double> const& position, engine::Vector3<double> const& scale,
                             engine::Matrix4x3rm<double>& frame);

void decompose_transform_frame(engine::Matrix4x3rm<double> const* frame, engine::Vector3<double>* rotation, engine::Vector3<double>* translation,
                               engine::Vector3<double>* scale);

}
