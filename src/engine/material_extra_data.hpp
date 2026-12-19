#pragma once

#include "engine/file_path.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct Texture;

struct MaterialExtraData {
    std::vector<std::shared_ptr<Texture>> textures;
    std::vector<Vector4<float>> vectors;
    IntrusivePointer<HighLevelShaderDescription> high_level_program;
    IntrusivePointer<RefObject> render_cache;
    std::int32_t main_texture_index = -1;

    ~MaterialExtraData();
    std::unique_ptr<MaterialExtraData> clone() const;
};
}
