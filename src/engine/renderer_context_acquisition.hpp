#pragma once

#include "engine/renderer_context_lock.hpp"

namespace engine {
struct Renderer;

struct RendererContextAcquisition {
    RendererContextLock lock;

    explicit RendererContextAcquisition(Renderer* renderer) : lock(renderer) {}
};
}
