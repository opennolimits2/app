#include "engine/opengl/gl_vertex_array.hpp"

#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl_draw.hpp"
#include "engine/opengl/opengl_resources.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context_lock.hpp"

namespace engine::opengl {
GLVertexArray::GLVertexArray() {
    glGenVertexArrays(1, &name);
}

GLVertexArray::~GLVertexArray() {
    RendererContextLock const context_lock(OpenGLRenderer::instance());
    auto& current = current_vertex_array;
    if (current == this) {
        current = nullptr;
        bound_element_buffer = 0;
        glBindVertexArray(0);
    }
    if (name != 0) {
        glDeleteVertexArrays(1, &name);
        name = 0;
    }
    element_buffer = 0;
}
}
