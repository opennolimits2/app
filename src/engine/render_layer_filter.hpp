#pragma once

#include <cstdint>

namespace engine {

struct RenderLayerFilter {
    bool submits_immediately = false;
    std::uint32_t layer_mask = 0;

    static RenderLayerFilter& instance();
    void set(std::uint32_t const* new_layer_mask, bool new_submits_immediately);
};

}
