#pragma once

#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_static_single_object.hpp"

#include <cstdint>

namespace nolimits {
struct FinalRenderChain : FinalRenderStaticSingleObject {
    explicit FinalRenderChain(ChainParameters const* chain_parameters);
    bool handle_message(void* raw_message) override;
    void render(engine::ViewState const* view, std::int32_t level_of_detail) override;

    double texture_speed;
    double texture_phase = 0.0;
    engine::IntrusivePointer<engine::EntityParameters> shader_parameters;
};
}
