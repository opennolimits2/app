#pragma once

#include "engine/renderer_context.hpp"

namespace engine {
struct Renderer;

struct RendererContextLock {
    RendererContext* context = nullptr;
    bool locked = false;

    explicit RendererContextLock(Renderer* renderer);
    RendererContextLock(RendererContextLock const&) = delete;
    RendererContextLock& operator=(RendererContextLock const&) = delete;
    ~RendererContextLock();
};
}
