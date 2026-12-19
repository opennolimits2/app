#pragma once

#include "engine/renderer_backend.hpp"
#include "engine/renderer_probe.hpp"

#include <memory>
#include <span>
#include <string_view>

namespace engine {

struct Renderer;

struct RendererFactory {
    static std::span<RendererBackend const> available();
    static char const* name(RendererBackend backend);
    static char const* title(RendererBackend backend);
    static RendererBackend backend_named(std::string_view text);
    static RendererProbe probe(RendererBackend backend);
    static bool create(RendererBackend requested, std::span<RendererBackend const> failed);
    static RendererBackend active();

private:
    static std::unique_ptr<Renderer> construct(RendererBackend backend);
    static RendererBackend& active_backend();
};

}
