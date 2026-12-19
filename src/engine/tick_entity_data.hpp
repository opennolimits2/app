#pragma once

#include <cstdint>

namespace engine {

struct TickEntityData {
    float step_time = 0;
    float frame_time = 0;
    std::int32_t step_index = 0;
    std::int32_t step_count = 0;
    bool paused = false;
    bool first_step = false;
    bool last_step = false;
};

}
