#pragma once

#include "engine/renderer_context.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace engine {
struct Texture;
}

namespace nolimits {
struct SkyLuminanceModel;

struct ParkOwnedObject {
    std::unique_ptr<SkyLuminanceModel> owned_state;
    std::shared_ptr<engine::Texture> first_shared;
    std::shared_ptr<engine::Texture> second_shared;
    bool textures_changed = false;

    void compute_sky_parameters(std::span<engine::Vector4<float>, 8> parameters, bool underwater, float camera_height);
    ParkOwnedObject();
    ~ParkOwnedObject();
    ParkOwnedObject(ParkOwnedObject const&) = delete;
    ParkOwnedObject& operator=(ParkOwnedObject const&) = delete;
    void prepare_render(engine::RendererContext* context);
};
}
