#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/flags.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
struct JobState;
}

namespace nolimits {
enum class TextureFillFlag {
    directory_layout = 1u << 0,
    color_map = 1u << 1,
    normal_map = 1u << 2,
    specular_map = 1u << 3,
    metallic_map = 1u << 4,
    smoothness_map = 1u << 5,
    generate_missing = 1u << 6,
    signed_add_map = 1u << 7,
};
}

template <>
inline constexpr bool is_flag_enum<nolimits::TextureFillFlag> = true;

namespace nolimits {
enum class MaterialTextureSlot {
    diffuse,
    color,
    normal,
    opacity,
    signed_add,
    smoothness,
    metallic,
    specular,
    ambient,
};

struct TexturedMaterialRequest {
    std::int32_t color = static_cast<std::int32_t>(0xff000000);
    std::array<engine::FilePath, 0x9> textures;
    std::array<std::string, 0x3> names;
    engine::PackedColor default_diffuse_color{0xff808080};
    float parameter = 0;
    float default_metallic = 0;
    float default_smoothness = 0;
    bool pbr_workflow = false;
    bool uses_color_map = false;
    bool roughness_map = false;
    bool color_multiply = false;
    bool ignore_diffuse_map = false;
    bool blend_color_only = false;
    std::uint16_t flags = 0;

    engine::FilePath& texture(MaterialTextureSlot slot) {
        return textures[static_cast<std::size_t>(slot)];
    }
};
}
