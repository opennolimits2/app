#pragma once

#include "engine/prog_mesh_lod_sorting.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct FilePath;
struct JobState;

struct ProgMeshLodSettings {
    std::array<ProgMeshLodSetting, 5> entries;
    std::int32_t count = 0;
    bool discrete_mode = true;

    void normalize();
    bool load(JobState* job_state, FilePath const* path);
    void shift_down(std::int64_t index);
};
}
