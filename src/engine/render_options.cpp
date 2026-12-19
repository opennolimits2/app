#include "engine/render_options.hpp"

#include "engine/engine_option.hpp"

namespace engine {
RenderOptions& RenderOptions::instance() {
    static RenderOptions options;
    return options;
}
}
