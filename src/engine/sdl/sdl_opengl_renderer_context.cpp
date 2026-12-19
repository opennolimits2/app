#include "engine/sdl/sdl_opengl_renderer_context.hpp"

#include "engine/controller_state.hpp"
#include "engine/opengl/default_framebuffer.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/sdl/sdl_default_framebuffer.hpp"
#include "engine/sdl/sdl_native.hpp"
#include "engine/sdl/sdl_opengl_renderer.hpp"
#include "engine/sdl/sdl_renderer_state.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <mutex>
#include <stdexcept>

namespace engine::sdl {
namespace {
std::recursive_mutex& context_mutex() {
    static std::recursive_mutex instance;
    return instance;
}
}

SDLOpenGLRenderer& SDLOpenGLRendererContext::owner() const {
    return *static_cast<SDLOpenGLRenderer*>(renderer);
}

void SDLOpenGLRendererContext::make_current() {
    auto const& window = renderer_state().window;
    SDL_GL_MakeCurrent(sdl::native_window(window), static_cast<SDL_GLContext>(owner().opengl_window.context));
}

void SDLOpenGLRendererContext::done_current() {
    auto const& window = renderer_state().window;
    SDL_GL_MakeCurrent(sdl::native_window(window), nullptr);
}

void SDLOpenGLRendererContext::lock() {
    context_mutex().lock();
    ++lock_count;
}

void SDLOpenGLRendererContext::unlock() {
    --lock_count;
    context_mutex().unlock();
}

bool SDLOpenGLRendererContext::flush() {
    auto const skipped = owner().opengl_window.context == nullptr || !renderer_state().window.open;
    if (!skipped) {
        bind_back_buffer();
        glFlush();
    }
    return !skipped;
}

void SDLOpenGLRendererContext::present() {
    auto& opengl_renderer = owner();
    if (opengl_renderer.opengl_window.context == nullptr || !renderer_state().window.open) {
        return;
    }
    if (opengl_renderer.opengl_window.double_buffered) {
        opengl_renderer.swap_window_buffers();
        return;
    }
    auto const bindings = sdl::present_default_framebuffer();
    glFlush();
    bindings.restore();
}

bool SDLOpenGLRendererContext::get_boolean(RendererContextBoolean type) const {
    auto const& opengl_renderer = owner();
    if (type == RendererContextBoolean::vertical_sync) {
        return opengl_renderer.vertical_sync;
    }
    if (type == RendererContextBoolean::multisampling) {
        return opengl_renderer.opengl_window.multisample_enabled;
    }
    return GLRendererContext::get_boolean(type);
}

void SDLOpenGLRendererContext::set_boolean(RendererContextBoolean type, bool value) const {
    auto& opengl_renderer = owner();
    if (type == RendererContextBoolean::vertical_sync) {
        if (opengl_renderer.vertical_sync == value) {
            return;
        }
        opengl_renderer.vertical_sync = value;
        SDL_GL_SetSwapInterval(value ? 1 : 0);
        return;
    }
    if (type != RendererContextBoolean::multisampling) {
        throw std::runtime_error("SDLOpenGLRendererContext::set_boolean unknown enum");
    }
    auto const& modes = opengl_renderer.multisample_modes;
    if (modes.empty()) {
        return;
    }
    auto& window = opengl_renderer.opengl_window;
    if (modes.back() < 2 || !renderer_state().window.open || window.multisample_enabled == value) {
        return;
    }
    window.multisample_enabled = value;
    if (!value) {
        glDisable(GL_MULTISAMPLE);
        return;
    }
    glEnable(GL_MULTISAMPLE);
}
}
