#pragma once

#include "engine/opengl/gl_renderer_context.hpp"

#include <cstdint>

namespace engine::sdl {
struct SDLOpenGLRenderer;

struct SDLOpenGLRendererContext : opengl::GLRendererContext {
    void make_current() override;
    void done_current() override;
    void lock() override;
    void unlock() override;
    bool flush() override;
    void present() override;
    bool get_boolean(RendererContextBoolean type) const override;
    void set_boolean(RendererContextBoolean type, bool value) const override;

private:
    SDLOpenGLRenderer& owner() const;
};
}
