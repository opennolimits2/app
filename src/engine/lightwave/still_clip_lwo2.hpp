#pragma once

#include "engine/lightwave/lightwave_object.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace engine::lightwave {
struct StillClip_LWO2 : Clip_LWO2 {
    std::string file_name;

    StillClip_LWO2(std::int32_t index, std::string const& file_name);
};
}
