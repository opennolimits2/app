#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct ProgMeshLodSetting {
    double relative_collapse = 0;
    double distance = 0;
    std::int32_t level = 0;

    void store(double new_relative_collapse, double new_distance);
};
}
