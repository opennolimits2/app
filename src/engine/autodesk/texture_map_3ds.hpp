#pragma once

#include "engine/file_path.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

#include <cstdint>
#include <string>

namespace engine::autodesk {
struct TextureMap_3DS {
    std::string file_name;
    float u_scale = 1;
    float v_scale = 1;
    float u_offset = 0;
    float v_offset = 0;
    std::uint16_t percent = 0;
    std::int16_t bump_percent = 0;

    void set_file_name(char const* text);
    bool has_file_name() const;
};
}
