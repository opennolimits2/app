#pragma once

#include <vector>

namespace engine {

struct Shader;

struct PendingShaders {
    std::vector<Shader*> shaders;
    std::vector<Shader*> diffuse_decal_shaders;
    bool diffuse_decal_pass = false;

    static PendingShaders& instance();
    std::vector<Shader*>& list_for(Shader const& shader);
    std::vector<Shader*>& flushed_list();
    void shrink_to_fit();
    void clear();
};

}
