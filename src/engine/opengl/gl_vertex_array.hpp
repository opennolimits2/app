#pragma once

#include "engine/opengl/opengl.hpp"

namespace engine::opengl {
struct GLVertexArray {
    GLuint name = 0;
    GLuint element_buffer = 0;
    GLuint instance_binding = 0;

    GLVertexArray();
    ~GLVertexArray();
    GLVertexArray(GLVertexArray const&) = delete;
    GLVertexArray& operator=(GLVertexArray const&) = delete;
};
}
