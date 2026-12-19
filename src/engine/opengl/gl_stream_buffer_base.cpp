#include "engine/opengl/gl_stream_buffer_base.hpp"

#include "engine/opengl/default_framebuffer.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl_resources.hpp"

namespace engine::opengl {
void GLStreamBufferBase::unbind_array_buffer() {
    if (bound_array_buffer() == 0) {
        return;
    }
    bound_array_buffer() = 0;
    ++array_buffer_bind_count;
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}
}
