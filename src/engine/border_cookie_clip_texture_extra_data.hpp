#pragma once

#include "engine/texture_extra_data.hpp"
#include "engine/vector.hpp"

namespace engine {

struct BorderCookieClipTextureExtraData : TextureExtraData {
    Vector4<float> bounds = {.x = 0.0f, .y = 1.0f, .z = 0.0f, .w = 1.0f};
};

}
