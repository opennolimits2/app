#pragma once

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct StationPlatformPart {
    engine::FilePath object_path;
    double distance_offset = 0;
    engine::Matrix4x3rm<float> transform = engine::Matrix4x3rm<float>::identity();
    bool removes_roll = true;
};
}
