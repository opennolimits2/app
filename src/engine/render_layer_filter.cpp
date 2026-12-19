#include "engine/render_layer_filter.hpp"

#include <cstdint>

namespace engine {

RenderLayerFilter& RenderLayerFilter::instance() {
    static RenderLayerFilter filter = {.submits_immediately = true, .layer_mask = UINT32_MAX};
    return filter;
}

void RenderLayerFilter::set(std::uint32_t const* new_layer_mask, bool new_submits_immediately) {
    layer_mask = *new_layer_mask;
    submits_immediately = new_submits_immediately;
}

}
