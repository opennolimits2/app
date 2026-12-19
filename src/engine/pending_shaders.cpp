#include "engine/pending_shaders.hpp"

#include "engine/shader.hpp"
#include "engine/shader_flag.hpp"

namespace engine {

PendingShaders& PendingShaders::instance() {
    static PendingShaders pending;
    return pending;
}

std::vector<Shader*>& PendingShaders::list_for(Shader const& shader) {
    return has_flag(shader.setup.flags, ShaderFlag::diffuse_decal) ? diffuse_decal_shaders : shaders;
}

std::vector<Shader*>& PendingShaders::flushed_list() {
    return diffuse_decal_pass ? diffuse_decal_shaders : shaders;
}

void PendingShaders::shrink_to_fit() {
    shaders.shrink_to_fit();
    diffuse_decal_shaders.shrink_to_fit();
}

void PendingShaders::clear() {
    shaders.clear();
    diffuse_decal_shaders.clear();
}

}
