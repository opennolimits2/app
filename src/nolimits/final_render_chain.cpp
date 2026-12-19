#include "nolimits/final_render_chain.hpp"

#include "engine/program_environment.hpp"
#include "nolimits/final_render_advance_chain_message.hpp"
#include "nolimits/final_render_level_of_detail.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/track_style.hpp"

#include <cmath>
#include <cstdint>

namespace nolimits {
void FinalRenderChain::render(engine::ViewState const* view, std::int32_t) {
    element.render_moveable(this, *view);
}

bool FinalRenderChain::handle_message(void* raw_message) {
    auto* const message = static_cast<engine::EntityMessage*>(raw_message);
    if (message->type == engine::GameObjectMessageType::user_defined) {
        if (message->identifier != final_render_chain_advance_identifier()) {
            return false;
        }
        auto const advance = static_cast<FinalRenderAdvanceChainMessage const*>(message)->distance * texture_speed;
        auto const sum = texture_phase + advance;
        auto const phase = sum - std::floor(sum);
        texture_phase = phase;
        shader_parameters->values.front().x = static_cast<float>(phase);
        return true;
    }
    if (message->type == engine::GameObjectMessageType::shader_parameters) {
        static_cast<engine::EntityMessageGetEntityParams*>(message)->parameters = shader_parameters.get();
        return true;
    }
    return engine::GameObject::handle_message(message);
}

FinalRenderChain::FinalRenderChain(ChainParameters const* chain_parameters) {
    engine::EntityParameters::resize_shader_parameter_block(shader_parameters, 1);
    texture_speed = 0.84 / (chain_parameters->chain_width * 0.75);
}
}
