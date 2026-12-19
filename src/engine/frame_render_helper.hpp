#pragma once

#include "engine/background_job.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/procedural_water_bump_helper.hpp"
#include "engine/renderer.hpp"
#include "engine/shared_resource.hpp"

#include <functional>
#include <memory>

namespace engine {
struct FrameRenderHelper : engine::SharedResource {
    FrameRenderHelper();
    ~FrameRenderHelper() override;

    engine::IntrusivePointer<engine::ProceduralWaterBumpHelper::Impl> data;
    std::shared_ptr<engine::Texture> const& bump_texture() const;
    engine::NormalMapChannels normal_map_channels() const;
    void run();
};
}
