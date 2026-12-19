#pragma once

#include <array>

namespace engine {
struct TextureRotation {
    std::array<std::array<float, 4>, 2> rows{};

    explicit TextureRotation(double angle);
};
}
