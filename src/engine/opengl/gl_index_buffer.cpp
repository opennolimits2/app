#include "engine/opengl/gl_index_buffer.hpp"

#include "engine/index_buffer.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl_draw.hpp"
#include "engine/opengl/opengl_resources.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context_lock.hpp"

#include <cstdint>

namespace engine::opengl {
GLIndexBuffer::GLIndexBuffer(bool pooled) : IndexBuffer(pooled) {
    glGenBuffers(1, &buffer_name);
}

void GLIndexBuffer::bind(RendererContext const* context) {
    auto const name = buffer_name;
    if (bound_element_buffer != name) {
        bind_element_buffer(name);
    }
    if (!upload_pending) {
        return;
    }
    upload(context, false);
}

void GLIndexBuffer::upload(RendererContext const*, bool bind_temporarily) {
    upload_pending = false;
    auto const size = static_cast<GLsizeiptr>(count) * 2;
    if (!bind_temporarily) {
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, size, indices.data(), GL_STATIC_DRAW);
        account_uploaded_size(size);
        return;
    }
    auto const name = buffer_name;
    auto const previous = bound_element_buffer;
    if (previous != name) {
        bind_element_buffer(name);
    }
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, size, indices.data(), GL_STATIC_DRAW);
    if (bound_element_buffer != previous) {
        bind_element_buffer(previous);
    }
    account_uploaded_size(size);
}

void GLIndexBuffer::upload_if_pending() {
    if (!upload_pending) {
        return;
    }
    upload_pending = false;
    auto const size = static_cast<GLsizeiptr>(count) * 2;
    auto const name = buffer_name;
    auto const previous = bound_element_buffer;
    if (previous != name) {
        bind_element_buffer(name);
    }
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, size, indices.data(), GL_STATIC_DRAW);
    if (bound_element_buffer != previous) {
        bind_element_buffer(previous);
    }
    account_uploaded_size(size);
}

void GLIndexBuffer::lock() {
    locked = true;
}

void GLIndexBuffer::unlock() {
    upload_pending = true;
    locked = false;
}

GLIndexBuffer::~GLIndexBuffer() {
    if (buffer_name != 0) {
        RendererContextLock const lock(OpenGLRenderer::instance());
        release_element_buffer_binding(buffer_name);
        glDeleteBuffers(1, &buffer_name);
        account_uploaded_size(0);
        buffer_name = 0;
    }
}
}
