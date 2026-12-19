#include "engine/renderer_context_lock.hpp"

#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"

namespace engine {
RendererContextLock::RendererContextLock(Renderer* renderer) {
    context = RendererContext::acquire(renderer, &locked);
}

RendererContextLock::~RendererContextLock() {
    context->release(locked);
}
}
