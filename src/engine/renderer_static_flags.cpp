#include "engine/renderer_static_flags.hpp"

namespace engine {
RendererStaticFlags& RendererStaticFlags::instance() {
    static RendererStaticFlags flags;
    return flags;
}
}
