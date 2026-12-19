#pragma once

#include "engine/bitmap.hpp"
#include "engine/ref_object.hpp"
#include "engine/render_targets.hpp"
#include "engine/smaa_manager.hpp"

namespace engine {
struct PostEffectRenderStates : RefObject {
    ~PostEffectRenderStates() override;

    PostEffectShaders shaders;

    bool initialize(JobState& job);
    static IntrusivePointer<PostEffectRenderStates>& singleton();
};
}
