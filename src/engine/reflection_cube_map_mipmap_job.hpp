#pragma once

#include "engine/background_job.hpp"
#include "engine/render_pass_creation.hpp"
#include "engine/renderer.hpp"
#include "engine/shared_resource.hpp"

#include <cstdint>

namespace engine {
struct ReflectionCubeMapHelper;

struct ReflectionCubeMapMipmapJob : engine::BackgroundJob {
    ReflectionCubeMapHelper* owner = nullptr;
    std::int32_t blur_count = 0;

    void run() override;
};
}
