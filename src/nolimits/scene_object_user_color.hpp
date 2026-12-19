#pragma once

#include "engine/color.hpp"
#include "engine/job_state.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <string>

namespace nolimits {
struct SceneObjectUserColor {
    std::string label;
    std::string light_sources;
    engine::PackedColor default_color = {.channels = 0xff000000};
    std::int32_t slot = 0;

    void shrink_to_fit();
};
}
