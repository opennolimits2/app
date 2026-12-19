#pragma once

#include "engine/texture.hpp"

#include <cstdint>

namespace nolimits {
struct SceneObjectInstanceEffect {
    bool enabled = false;

    void set_enabled(bool value);
};
}
