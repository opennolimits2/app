#include "engine/log_function.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl_tools.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/sdl/sdl_default_framebuffer.hpp"
#include "engine/sdl/sdl_native.hpp"
#include "engine/sdl/sdl_opengl_renderer.hpp"
#include "engine/sdl/sdl_renderer_state.hpp"
#include "engine/window_flags.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::sdl {

namespace {

struct ContextVersion {
    std::int32_t major;
    std::int32_t minor;
};
constexpr std::array<ContextVersion, 8> requested_context_versions = {{{4, 6}, {4, 5}, {4, 4}, {4, 3}, {4, 2}, {4, 1}, {4, 0}, {3, 3}}};
constexpr std::int32_t BITS_PER_COLOR_CHANNEL = 8;

constexpr std::int32_t FIRST_MULTISAMPLE_COUNT = 2;

std::int32_t context_attribute(SDL_GLAttr attribute) {
    int value = 0;
    SDL_GL_GetAttribute(attribute, &value);
    return value;
}

}

void SDLOpenGLRenderer::set_context_attributes(std::int32_t alpha_size, std::int32_t depth_size, std::int32_t stencil_size, bool core_profile) {
    SDL_GL_ResetAttributes();
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, BITS_PER_COLOR_CHANNEL);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, BITS_PER_COLOR_CHANNEL);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, BITS_PER_COLOR_CHANNEL);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, alpha_size);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, depth_size);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, stencil_size);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_ACCELERATED_VISUAL, 1);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0);
    if (core_profile) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    }
}

bool SDLOpenGLRenderer::create_window(char const* title, WindowMode mode, std::uint32_t const* flags_pointer, std::int64_t, bool,
                                      gui::Rect const* rectangle, std::uint8_t multisample_quality) {
    auto& platform_window = renderer_state().window;
    auto& window = opengl_window;
    auto const flags = *flags_pointer;
    auto const color_size = (flags & WindowFlags::deep_depth_buffer) == 0 ? 16 : 24;
    auto const modern_profile = this->modern_profile;
    leveled_log()(LogLevel::detail, "%s", "createWindow...\n");
    auto* const head_mounted = head_mounted_display();
    auto const without_head_mounted = head_mounted == nullptr;
    context_needs_locking = head_mounted != nullptr;
    RendererContextLock const context_lock(this);
    reset_window_state(title);
    auto const stencil_size = static_cast<std::int32_t>(flags & WindowFlags::stencil_buffer);
    auto const depth_size = (flags & WindowFlags::depth_buffer) != 0 ? color_size : 0;
    auto const bits_per_pixel = static_cast<std::int32_t>(current_display_mode.bits_per_pixel);
    auto const alpha_size = bits_per_pixel > 23 ? static_cast<std::int32_t>((flags >> 1) & 8) : 0;
    window.double_buffered = true;
    multisample_modes.assign(1, 0);
    auto const failed = [&](char const* message) {
        if (message != nullptr) {
            log_at_level(LogLevel::error)(message);
        }
        leveled_log()(LogLevel::detail, "%s", "...failed\n");
        destroy_window(false);
        return false;
    };
    set_context_attributes(alpha_size, depth_size, stencil_size, modern_profile);
    if (!create_native_window(title, mode, flags, rectangle, SDL_WINDOW_OPENGL)) {
        return failed(nullptr);
    }
    auto* const native = sdl::native_window(platform_window);
    leveled_log()(LogLevel::detail, "%s", "Creating context...\n");
    if (modern_profile) {
        for (auto const version : requested_context_versions) {
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, version.major);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, version.minor);
            window.context = SDL_GL_CreateContext(native);
            if (window.context != nullptr) {
                break;
            }
        }
    } else {
        window.context = SDL_GL_CreateContext(native);
    }
    if (window.context == nullptr) {
        log_at_level(LogLevel::error)("Cannot create context: %s\n", SDL_GetError());
        return failed(nullptr);
    }
    SDL_GL_MakeCurrent(native, static_cast<SDL_GLContext>(window.context));
#if defined(_WIN32)
    gladLoadGL(reinterpret_cast<GLADloadfunc>(SDL_GL_GetProcAddress));
#endif
    initialize_native_window();
    auto* const capabilities = &this->capabilities;
    capabilities->detect_vendor();
    capabilities->log_driver_strings();
    renderer_class =
        renderer_class_of_context_version(context_attribute(SDL_GL_CONTEXT_MAJOR_VERSION), context_attribute(SDL_GL_CONTEXT_MINOR_VERSION));
    leveled_log()(LogLevel::detail, "%s", "Getting current parameters...\n");
    window.accelerated = context_attribute(SDL_GL_ACCELERATED_VISUAL) != 0;
    window.stencil_size = context_attribute(SDL_GL_STENCIL_SIZE);
    auto const maximum_samples = sdl::maximum_multisample_samples();
    for (auto samples = FIRST_MULTISAMPLE_COUNT; samples <= maximum_samples; samples *= 2) {
        log_at_level(LogLevel::detail)("MSAA samples found: %d\n", samples);
        multisample_modes.push_back(samples);
    }
    auto const& modes = multisample_modes;
    auto const mode_count = static_cast<std::uint32_t>(modes.size());
    auto const selected_mode = static_cast<std::uint8_t>(mode_count) > multisample_quality ? std::uint32_t{multisample_quality} : mode_count - 1;
    window.multisample_samples = modes[selected_mode & 0xff];
    auto const largest = modes.back();
    auto supported = largest > 1;
    if (largest >= FIRST_MULTISAMPLE_COUNT && !modern_profile) {
        supported = capabilities->extension_supported("GL_ARB_multisample");
    }
    window.multisample_supported = supported;
    if (!supported) {
        leveled_log()(LogLevel::detail, "%s", "MSAA not found!\n");
    }
    window.multisample_mode = 0;
    window.multisample_enabled = false;
    auto const wanted_samples = window.multisample_samples;
    auto const searched = modes.size() > 1 ? modes.size() : 1;
    for (std::size_t index = 0; index < searched; ++index) {
        if (modes[index] == wanted_samples) {
            window.multisample_mode = static_cast<std::uint8_t>(index);
            break;
        }
    }
    log_at_level(LogLevel::detail)("Colorsize: %d\n", BITS_PER_COLOR_CHANNEL * 3);
    log_at_level(LogLevel::detail)("Alphasize: %d\n", context_attribute(SDL_GL_ALPHA_SIZE));
    log_at_level(LogLevel::detail)("Depthsize: %d\n", context_attribute(SDL_GL_DEPTH_SIZE));
    log_at_level(LogLevel::detail)("Stencilsize: %d\n", window.stencil_size);
    auto const swap_interval = (without_head_mounted ? 1u : 0u) & flags;
    log_at_level(LogLevel::detail)("Setting SwapInterval: %d\n", swap_interval);
    SDL_GL_SetSwapInterval(static_cast<int>(swap_interval));
    vertical_sync = swap_interval != 0;
    mark_window_open();
    std::array<float, 4> clear_color;
    get_vector(RendererVector::window_background_color, clear_color.data());
    glClearColor(clear_color[0], clear_color[1], clear_color[2], clear_color[3]);
    glClearStencil(0);
    glClear(0x4500);
    if (window.double_buffered) {
        swap_window_buffers();
    } else {
        glFlush();
    }
    engine::back_buffer_size() = platform_window.back_buffer_size;
    if (!create_device_objects(&engine::back_buffer_size())) {
        log_at_level(LogLevel::error)("Cannot initialize OpenGL\n");
        return failed(nullptr);
    }
    window.multisample_samples = sdl::install_default_framebuffer(platform_window, supported ? window.multisample_samples : 0);
    window.multisample_enabled = false;
    if (window.multisample_supported) {
        if (window.multisample_samples >= FIRST_MULTISAMPLE_COUNT) {
            log_at_level(LogLevel::detail)("Enabling MSAA with %d samples (quality %d)\n", window.multisample_samples, selected_mode & 0xff);
            glEnable(GL_MULTISAMPLE);
            window.multisample_enabled = true;
        }
        if (capabilities->extension_supported("GL_NV_multisample_filter_hint")) {
            glHint(0x8534, GL_NICEST);
        }
    }
    if (head_mounted != nullptr) {
        context_needs_locking = head_mounted->requires_context_locking();
    }
    initialize_device_state(&platform_window.back_buffer_size, &engine::back_buffer_size());
    leveled_log()(LogLevel::detail, "%s", "...success\n");
    return true;
}

}
