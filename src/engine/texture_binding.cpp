#include "engine/texture_binding.hpp"

#include "engine/allege.hpp"
#include "engine/engine_textures.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/material.hpp"
#include "engine/render_targets.hpp"
#include "engine/shader_program.hpp"
#include "engine/universal_render_program.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
void TextureBinding::set_engine_texture(std::int32_t texture_index) {
    type = TextureBindingType::texture_slot;
    value = static_cast<std::uint32_t>(texture_index);
}

void TextureBinding::set_extra_texture(std::int32_t texture_index, Material const* material) {
    type = TextureBindingType::texture;
    texture.reset();
    if (texture_index >= 0 && material != nullptr) {
        auto const index = static_cast<std::uint32_t>(texture_index);
        if (material->extra_texture_count() > index) {
            texture = *material->extra_texture(index);
        }
    }
    if (texture) {
        return;
    }
    texture = white_texture();
}

void TextureBinding::load(JobState& job, bool cube_map, std::vector<FilePath> const& paths, TextureFlag const* load_flags,
                          PixelFormat pixel_format, bool scaled, bool parallax, float scale) {
    type = TextureBindingType::texture;
    if (cube_map) {
        auto const count = paths.size();
        if (count == 1) {
            if (paths[0].text.empty()) {
                Tools::intern_error("Empty path");
            }
            auto flags_copy = *load_flags;
            texture = load_cube_map_texture(job, paths[0], pixel_format, &flags_copy);
        } else if (count == 6) {
            for (auto const& face : paths) {
                if (face.text.empty()) {
                    Tools::intern_error("Empty path");
                }
            }
            auto flags_copy = *load_flags;
            texture = load_cube_map_faces_texture(job, paths.data(), pixel_format, &flags_copy);
        }
        pump_job_progress(&job, false);
        return;
    }
    if (!paths.empty()) {
        if (paths[0].text.empty()) {
            Tools::intern_error("Empty path");
        }
        auto flags_copy = *load_flags;
        if (scaled) {
            auto const options = parallax ? BumpTextureOption::scaled | BumpTextureOption::parallax : BumpTextureOption::scaled;
            texture = load_bump_texture(job, paths[0], options, PixelFormat::rgba8, &flags_copy, scale);
        } else {
            texture = load_texture(job, paths[0], pixel_format, &flags_copy, nullptr);
        }
    }
    if (!texture) {
        texture = create_constant_color_texture(0xffffffffu, false);
    }
    pump_job_progress(&job, false);
}

void TextureBinding::load_animated(JobState& job, std::vector<FilePath> const& files, TextureFlag const* load_flags,
                                   PixelFormat pixel_format, bool scaled, bool parallax, float frequency, float scale) {
    animation_textures.clear();
    type = TextureBindingType::animated;
    animation_frequency = frequency;
    auto const count = files.size();
    if (count >= INT32_MAX) {
        Tools::intern_error("Too many animation frames");
    }
    animation_textures.reserve(count);
    for (auto const& file : files) {
        std::shared_ptr<Texture> frame;
        auto flags_copy = *load_flags;
        if (scaled) {
            auto const options = parallax ? BumpTextureOption::scaled | BumpTextureOption::parallax : BumpTextureOption::scaled;
            frame = load_bump_texture(job, file, options, PixelFormat::rgba8, &flags_copy, scale);
        } else {
            frame = load_texture(job, file, pixel_format, &flags_copy, nullptr);
        }
        if (frame) {
            animation_textures.push_back(frame);
        }
        pump_job_progress(&job, false);
    }
}
}
