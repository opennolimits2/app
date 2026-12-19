#include "engine/opengl/gl_shared_sampler.hpp"

#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/opengl/opengl_resources.hpp"
#include "engine/renderer.hpp"
#include "engine/weak_pointer_list.hpp"

#include <cstdint>

namespace engine::opengl {
bool GLSharedSampler::equals(BaseObject const* other) const {
    if (other == this) {
        return true;
    }
    if (other == nullptr) {
        return false;
    }
    auto const* sampler = dynamic_cast<GLSharedSampler const*>(other);
    if (sampler == nullptr) {
        return false;
    }
    return sampler->sampler_name == sampler_name;
}

GLSharedSampler::GLSharedSampler(GLuint name, TextureParameterMode mode, TextureFilter filter, bool clamp_s, bool clamp_t, bool clamp_r, bool global_filtering)
    : sampler_name(name), filter_level(filter), parameter_mode(mode), clamp_s(clamp_s), clamp_t(clamp_t), clamp_r(clamp_r),
      global_filtering(global_filtering) {
}

GLSharedSampler::~GLSharedSampler() {
    if (sampler_name != 0) {
        bool locked = false;
        auto* const context = RendererContext::acquire(OpenGLRenderer::instance(), &locked);
        unbind_sampler(context, sampler_name);
        glDeleteSamplers(1, &sampler_name);
        context->release(locked);
    }
    remove_expired_shared_samplers();
}

void remove_expired_shared_samplers() {
    remove_expired_weak_pointers(shared_samplers());
}
}
