#include "engine/opengl/opengl_program.hpp"

#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl_draw.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"

namespace engine::opengl {
glsl::ShaderReflection& GL3Shader::reflection_data() {
    return reflection;
}

GL3Shader::~GL3Shader() {
    if (shader_name != 0) {
        bool locked = false;
        auto* const context = RendererContext::acquire(OpenGLRenderer::instance(), &locked);
        glDeleteShader(shader_name);
        shader_name = 0;
        context->release(locked);
    }
    unregister_renderer_object();
}
}
