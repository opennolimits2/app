#include "engine/opengl/gl_render_buffer.hpp"

#include "engine/opengl/default_framebuffer.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/render_buffer.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"

#include <cstdint>

namespace engine::opengl {
GLRenderBuffer::GLRenderBuffer(GLuint buffer_name, PixelFormat format, BitmapSize const* size, std::uint8_t msaa, bool buffer_srgb)
    : RenderBuffer(format, size, msaa), name(buffer_name), srgb(buffer_srgb) {
}

GLRenderBuffer::~GLRenderBuffer() {
    bool locked = false;
    auto* const context = RendererContext::acquire(OpenGLRenderer::instance(), &locked);
    glDeleteRenderbuffers(1, &name);
    name = 0;
    context->release(locked);
}
}
