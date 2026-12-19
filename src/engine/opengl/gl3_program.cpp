#include "engine/opengl/opengl_program.hpp"

#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl_draw.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"

#include <memory>

namespace engine::opengl {
GL3Program::~GL3Program() {
    if (program_name != 0) {
        bool locked = false;
        auto* const context = RendererContext::acquire(OpenGLRenderer::instance(), &locked);
        if (current_program == program_name) {
            current_program = 0;
            glUseProgram(0);
        }
        glDeleteProgram(program_name);
        program_name = 0;
        context->release(locked);
    }
    vertex_shader.reset();
    fragment_shader.reset();
    unregister_renderer_object();
}
}
