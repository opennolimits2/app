#pragma once

#include "engine/game_object.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"

namespace nolimits {

struct FinalRenderStaticGameObject : engine::GameObject {
    FinalRenderStaticGameObject();
    void apply_instanced_model(engine::JobState* context, FinalRenderObjectCreateElementInterface* elements);
};

}
