#pragma once

#include "engine/color_channel_mask.hpp"
#include "engine/environment_parameters.hpp"
#include "engine/file_path.hpp"
#include "engine/pixel_format.hpp"
#include "engine/texture_flag.hpp"
#include "engine/universal_render_program.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct Material;

struct TextureBinding {
    std::string name;
    std::shared_ptr<Texture> texture;
    std::vector<std::shared_ptr<Texture>> animation_textures;
    std::shared_ptr<void> secondary_texture;
    std::int32_t unit = -1;
    std::uint32_t value = 0;
    float animation_frequency = 0;
    TextureFlag flags = {};
    TextureBindingType type = TextureBindingType::none;
    SamplerFilterType filter_level = SamplerFilterType::unspecified;
    bool clamp_s = false;
    bool clamp_t = false;
    bool clamp_r = false;
    bool no_sampler_from_texture = false;
    bool sampler_enabled = false;

    void set_engine_texture(std::int32_t texture_index);
    void set_extra_texture(std::int32_t texture_index, Material const* material);
    void load(JobState& job, bool cube_map, std::vector<FilePath> const& paths, TextureFlag const* load_flags, PixelFormat pixel_format,
              bool scaled, bool parallax, float scale);
    void load_animated(JobState& job, std::vector<FilePath> const& files, TextureFlag const* load_flags, PixelFormat pixel_format,
                       bool scaled, bool parallax, float frequency, float scale);
};
}
