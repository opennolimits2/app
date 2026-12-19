#pragma once

#include "engine/bitmap_size.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/pixel_format.hpp"
#include "engine/render_buffer.hpp"

#include <cstdint>

namespace engine::opengl {
struct GLRenderBuffer : RenderBuffer {
    GLRenderBuffer(GLuint buffer_name, PixelFormat format, BitmapSize const* size, std::uint8_t msaa, bool buffer_srgb);
    ~GLRenderBuffer() override;

    GLuint name = 0;
    bool srgb = false;
};
}
