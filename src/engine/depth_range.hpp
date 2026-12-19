#pragma once

#include <cstdint>

namespace engine {
struct DepthRange {
    bool enabled = false;
    float near = 0;
    float far = 0;
    float length = 0;
    float product = 0;
    float inverse_length = 0;
    float offset = 0;

    static DepthRange& instance();
};
}
