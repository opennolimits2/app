#pragma once

#include "engine/file_path.hpp"
#include "engine/vector.hpp"

#include <cstdint>

namespace nolimits {
struct ParkOverlay {
    engine::FilePath image;
    engine::Vector3<float> center{};
    float size = 100.0f;
    float rotation = 0;
    std::uint8_t transparency = 0x80;

    bool operator==(ParkOverlay const&) const = default;
};
}
