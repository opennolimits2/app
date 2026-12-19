#pragma once

#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/shader_flag.hpp"

namespace nolimits {
struct PathShaderKey {
    engine::IntrusivePointer<engine::RefObject> material;
    engine::ShaderFlag flags{};

    PathShaderKey(engine::RefObject* material, engine::ShaderFlag flags);
    bool operator<(PathShaderKey const& other) const;
};
}
