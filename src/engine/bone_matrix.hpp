#pragma once

#include "engine/matrix.hpp"

namespace engine {

struct BoneMatrix {
    Matrix4x3rm<float> skin = Matrix4x3rm<float>::identity();
    Matrix4x3rm<float> world = Matrix4x3rm<float>::identity();
};

}
