#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"

namespace nolimits {

struct TrackMeshContext;

engine::Vector2<double> curvature_between(engine::Matrix4x3rm<double> const& from, engine::Matrix4x3rm<double> const& to, double distance);

engine::Vector2<double> curvature_acceleration(engine::Vector2<double> const& curvature, engine::Matrix4x3rm<double> const& frame, double speed);

}
