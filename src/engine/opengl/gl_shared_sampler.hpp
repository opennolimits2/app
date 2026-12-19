#pragma once

#include "engine/bitmap.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/opengl/sampler_parameters.hpp"
#include "engine/texture.hpp"

namespace engine::opengl {
struct GLSharedSampler : SharedResource {
    GLSharedSampler(GLuint name, TextureParameterMode mode, TextureFilter filter, bool clamp_s, bool clamp_t, bool clamp_r, bool global_filtering);
    ~GLSharedSampler() override;
    bool equals(BaseObject const* other) const override;

    GLuint sampler_name = 0;
    TextureFilter filter_level = TextureFilter::bilinear;
    TextureParameterMode parameter_mode = TextureParameterMode::plain;
    bool clamp_s = false;
    bool clamp_t = false;
    bool clamp_r = false;
    bool global_filtering = false;
};
}
