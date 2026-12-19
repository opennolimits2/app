#pragma once

#include "engine/index_buffer.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/renderer_context.hpp"
#include "engine/texture.hpp"

#include <cstdint>

namespace engine::opengl {
struct GLIndexBuffer : IndexBuffer {
    explicit GLIndexBuffer(bool pooled);
    ~GLIndexBuffer() override;
    void lock() override;
    void unlock() override;
    void upload_if_pending() override;

    void bind(RendererContext const* context);
    void upload(RendererContext const* context, bool bind_temporarily);

    GLuint buffer_name = 0;
};
}
