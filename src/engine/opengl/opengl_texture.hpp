#pragma once

#include "engine/bitmap.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/opengl/sampler_parameters.hpp"
#include "engine/pixel_format.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {

struct Renderer;
struct RendererContext;
struct TextureImageLevels;



}

namespace engine::opengl {

struct GLSharedSampler;
struct GLTexture;
struct OpenGLRenderer;

std::shared_ptr<GLSharedSampler> obtain_shared_sampler(TextureParameterMode mode, bool clamp_s, bool clamp_t, bool clamp_r, TextureFilter filter,
                                                       bool global_filtering);


}
