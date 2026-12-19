#pragma once

#include "engine/pass_light_type.hpp"
#include "engine/render_program.hpp"
#include "engine/render_target_attachment_bit.hpp"

#include <memory>

namespace engine {
struct RenderPass;
struct VertexBufferBindSetup;

struct ShaderSetupPass {
    RenderTargetAttachmentBit state_flags{};
    RenderTargetAttachmentBit pass_flags{};
    std::shared_ptr<VertexBufferBindSetup> bind_setup;
    PassLightType light_type = PassLightType::none;
    RenderProgram commands;

    void set_flags(RenderPass const& pass);
};
}
