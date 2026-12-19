#include "engine/post_effect_render_states.hpp"

#include "engine/ref_object.hpp"
#include "engine/render_state_shader.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/shader_defines.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>

namespace engine {
namespace {
void define_multisample_input(ShaderDefineSet& defines) {
    defines.vertex.define("MSAA_INPUT");
    defines.fragment.define("MSAA_INPUT");
}

void keep_empty(ShaderDefineSet&) {}
}

PostEffectRenderStates::~PostEffectRenderStates() = default;

bool PostEffectRenderStates::initialize(JobState& job) {
    if (!create_render_state_shader(shaders.dof_down, job, "base:data/shaders/posteffects/dofdown.nlrp", "Failed to create material")) {
        return false;
    }
    if (!create_render_state_shader(shaders.dof_near_coc, job, "base:data/shaders/posteffects/dofnearcoc.nlrp", "Failed to create material")) {
        return false;
    }
    if (!create_render_state_shader(shaders.blur_3_pixel_2d, job, "base:data/shaders/posteffects/blur3pix_2D.nlrp", "Failed to create render state")) {
        return false;
    }
    if (!create_render_state_shader(shaders.blur_5_pixel_1d, job, "base:data/shaders/posteffects/blur5pix_1D.nlrp", "Failed to create render state")) {
        return false;
    }
    if (!create_render_state_shader(shaders.blur_7_pixel_1d, job, "base:data/shaders/posteffects/blur7pix_1D.nlrp", "Failed to create render state")) {
        return false;
    }
    if (!create_render_state_shader(shaders.blur_9_pixel_1d, job, "base:data/shaders/posteffects/blur9pix_1D.nlrp", "Failed to create render state")) {
        return false;
    }
    if (!create_render_state_shader(shaders.blur_11_pixel_1d, job, "base:data/shaders/posteffects/blur11pix_1D.nlrp", "Failed to create render state")) {
        return false;
    }
    if (!create_render_state_shader(shaders.blur_13_pixel_1d, job, "base:data/shaders/posteffects/blur13pix_1D.nlrp", "Failed to create render state")) {
        return false;
    }
    if (!create_render_state_shader(shaders.final, job, "base:data/shaders/posteffects/final.nlrp", "Failed to create render state")) {
        return false;
    }
    if (!create_render_state_shader(shaders.sharpness, job, "base:data/shaders/posteffects/sharpness.nlrp", "Failed to create render state")) {
        return false;
    }
    if (!create_render_state_shader(shaders.dof_final, job, "base:data/shaders/posteffects/doffinal.nlrp", "Failed to create render state")) {
        return false;
    }
    auto const multisample_input_supported = Renderer::instance()->get_boolean(RendererBoolean::texture_fetch);
    if (!create_render_state_shader(shaders.bloom_down, job, "base:data/shaders/posteffects/bloomdown.nlrp", "Failed to create material", keep_empty)) {
        return false;
    }
    if (multisample_input_supported &&
        !create_render_state_shader(shaders.bloom_down_msaa_input, job, "base:data/shaders/posteffects/bloomdown.nlrp", "Failed to create material", define_multisample_input)) {
        return false;
    }
    return create_render_state_shader(shaders.bloom_final, job, "base:data/shaders/posteffects/bloomfinal.nlrp", "Failed to create render state");
}

IntrusivePointer<PostEffectRenderStates>& PostEffectRenderStates::singleton() {
    static IntrusivePointer<PostEffectRenderStates> singleton;
    return singleton;
}
}
