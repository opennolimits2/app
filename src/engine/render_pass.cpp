#include "engine/render_pass.hpp"

#include "engine/render_targets.hpp"
#include "engine/shader_program.hpp"
#include "engine/texture_binding.hpp"

#include <algorithm>
#include <cstdint>

namespace engine {
bool RenderPass::blends(BlendFactor source, BlendFactor destination) const {
    if (!blend || source_blend != source) {
        return false;
    }
    return destination_blend == destination;
}

bool RenderPass::requires_shader_reflection() const {
    if (!uniform_block_bindings.empty()) {
        return true;
    }
    for (auto const& binding : texture_bindings) {
        if (!binding.name.empty()) {
            return true;
        }
    }
    return !sampler_bindings.empty();
}

bool RenderPass::is_additive_blend() const {
    return blends(BlendFactor::one, BlendFactor::one);
}

bool RenderPass::is_multiplicative_blend() const {
    if (!blend) {
        return false;
    }
    if (source_blend == BlendFactor::destination_color) {
        return destination_blend == BlendFactor::zero;
    }
    if (source_blend != BlendFactor::zero) {
        return false;
    }
    return destination_blend == BlendFactor::source_color;
}

bool RenderPass::is_alpha_blend() const {
    return blends(BlendFactor::source_alpha, BlendFactor::one_minus_source_alpha);
}

bool RenderPass::is_additive_alpha_blend() const {
    return blends(BlendFactor::source_alpha, BlendFactor::one);
}

bool RenderPass::is_premultiplied_blend() const {
    return blends(BlendFactor::one, BlendFactor::one_minus_source_alpha);
}

TextureBinding& RenderPass::add_texture(std::int32_t unit) {
    return texture_bindings.emplace_back(TextureBinding{.unit = unit});
}
}
