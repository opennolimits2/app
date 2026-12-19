#include "engine/texture_rotation.hpp"

#include <cmath>
#include <cstddef>

namespace engine {

TextureRotation::TextureRotation(double angle) {
    auto const sine = static_cast<float>(std::sin(angle));
    auto const cosine = static_cast<float>(std::cos(angle));
    rows[0][0] = cosine;
    rows[0][1] = -sine;
    rows[0][2] = 0.0f;
    auto const first_center = cosine * -0.5f + 0.5f;
    rows[0][3] = sine * 0.5f + first_center;
    rows[1][0] = sine;
    rows[1][1] = cosine;
    rows[1][2] = 0.0f;
    auto const second_center = sine * -0.5f + 0.5f;
    rows[1][3] = cosine * -0.5f + second_center;
}

}
