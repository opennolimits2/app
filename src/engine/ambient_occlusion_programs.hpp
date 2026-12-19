#pragma once

#include "engine/bitmap.hpp"
#include "engine/renderer.hpp"
#include "engine/smaa_manager.hpp"
#include "engine/texture.hpp"

#include <cstdint>
#include <memory>

namespace engine {
struct AmbientOcclusionPrograms {
    std::shared_ptr<Texture> rotation_disc_texture;
    std::shared_ptr<Shader> ssao_shader;
    std::shared_ptr<Shader> blur_shader;
    bool multisampled = false;

    bool create(JobState& job, bool use_multisampling);
};
}
