#include "engine/renderer_factory.hpp"

#include "engine/log_function.hpp"
#include "engine/renderer.hpp"
#include "engine/sdl/sdl_opengl_renderer.hpp"
#include "engine/sdl/sdl_vulkan_renderer.hpp"

#if defined(_WIN32)
#include "engine/dx11/direct3d11_library.hpp"
#include "engine/sdl/sdl_direct3d11_renderer.hpp"
#endif

#include <algorithm>
#include <array>
#include <string_view>
#include <vector>

namespace engine {

std::span<RendererBackend const> RendererFactory::available() {
    static constexpr std::array AVAILABLE = {
#if defined(_WIN32)
        RendererBackend::direct3d_11,
#endif
        RendererBackend::vulkan,
        RendererBackend::opengl,
    };
    return AVAILABLE;
}

char const* RendererFactory::name(RendererBackend backend) {
    switch (backend) {
    case RendererBackend::opengl:
        return "opengl";
    case RendererBackend::direct3d_11:
        return "d3d11";
    case RendererBackend::vulkan:
        return "vulkan";
    case RendererBackend::automatic:
        break;
    }
    return "automatic";
}

char const* RendererFactory::title(RendererBackend backend) {
    switch (backend) {
    case RendererBackend::opengl:
        return "OpenGL";
    case RendererBackend::direct3d_11:
        return "Direct3D 11";
    case RendererBackend::vulkan:
        return "Vulkan";
    case RendererBackend::automatic:
        break;
    }
    return "Automatic";
}

RendererBackend RendererFactory::backend_named(std::string_view text) {
    for (auto const backend : available()) {
        if (text == name(backend)) {
            return backend;
        }
    }
    return RendererBackend::automatic;
}

RendererProbe RendererFactory::probe(RendererBackend backend) {
    switch (backend) {
    case RendererBackend::vulkan:
        return sdl::SDLVulkanRenderer::probe();
    case RendererBackend::direct3d_11:
#if defined(_WIN32)
        if (dx11::Direct3D11Library::instance().supports_required_feature_level()) {
            return {.backend = backend, .usable = true};
        }
        return {.backend = backend, .reason = "the graphics card is not supporting all required features"};
#else
        return {.backend = backend, .reason = "Direct3D 11 is only available on Windows"};
#endif
    case RendererBackend::opengl:
        return {.backend = backend, .usable = true};
    case RendererBackend::automatic:
        break;
    }
    return {.backend = backend, .reason = "unknown renderer"};
}

bool RendererFactory::create(RendererBackend requested, std::span<RendererBackend const> failed) {
    if (Renderer::instance() != nullptr) {
        return true;
    }
    std::vector<RendererBackend> candidates;
    if (requested != RendererBackend::automatic) {
        candidates.push_back(requested);
    }
    for (auto const backend : available()) {
        if (backend != requested) {
            candidates.push_back(backend);
        }
    }
    for (auto const backend : candidates) {
        if (std::ranges::find(failed, backend) != failed.end()) {
            continue;
        }
        auto const result = probe(backend);
        if (!result.usable || result.software) {
            leveled_log()(backend == requested ? LogLevel::warning : LogLevel::detail, "Renderer %s not used: %s\n", title(backend),
                          result.software ? "software device" : result.reason.c_str());
            continue;
        }
        if (requested != RendererBackend::automatic && backend != requested) {
            log_warning("%s could not be started, using %s.\n", title(requested), title(backend));
        }
        Renderer::owned_instance() = construct(backend);
        active_backend() = backend;
        return Renderer::instance() != nullptr;
    }
    return false;
}

RendererBackend RendererFactory::active() {
    return active_backend();
}

RendererBackend& RendererFactory::active_backend() {
    static auto backend = RendererBackend::automatic;
    return backend;
}

std::unique_ptr<Renderer> RendererFactory::construct(RendererBackend backend) {
    switch (backend) {
    case RendererBackend::vulkan:
        return std::make_unique<sdl::SDLVulkanRenderer>();
#if defined(_WIN32)
    case RendererBackend::direct3d_11:
        return std::make_unique<sdl::SDLDirect3D11Renderer>();
#endif
    default:
        return std::make_unique<sdl::SDLOpenGLRenderer>();
    }
}

}
