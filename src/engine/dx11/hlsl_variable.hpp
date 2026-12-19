#pragma once

#include <cstdint>
#include <string>

namespace engine::dx11 {
enum class HLSLVariableType : std::uint8_t {
    vector = 1,
    sampler_2d = 9,
    sampler_cube = 10,
    sampler_shadow = 11,
    sampler_2d_ms = 12,
};

struct HLSLVariable {
    std::string name;
    std::int32_t component_count = 0;
    std::int32_t element_count = 0;
    std::int32_t base_offset = -1;
    HLSLVariableType type = HLSLVariableType::vector;
    bool level_zero = false;
};
}
