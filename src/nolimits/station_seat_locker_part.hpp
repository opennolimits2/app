#pragma once

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"

#include <cstddef>

namespace nolimits {
struct StationSeatLockerPart {
    engine::FilePath object_path;
    engine::Matrix4x3rm<float> transform = engine::Matrix4x3rm<float>::identity();
    double distance_offset = 0;
};
}
