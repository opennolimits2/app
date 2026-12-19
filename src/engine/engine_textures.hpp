#pragma once

#include "engine/file_path.hpp"
#include "engine/flags.hpp"
#include "engine/pixel_format.hpp"
#include "engine/texture_flag.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace engine {
struct Bitmap;
struct JobState;

struct CombinedTextureSource {
    FilePath path;
    std::string expression;
    FilePath save_path;

    void apply_pixel_expression(JobState& job, Bitmap& bitmap) const;
};

struct Texture;
struct TextureLoadOptions;

enum class BumpTextureOption : std::uint8_t {
    scaled = 1u << 0,
    parallax = 1u << 1,
    inverted_alpha = 1u << 2,
    transparent_alpha = 1u << 3,
    opaque_alpha = 1u << 4,
};

std::shared_ptr<Texture> white_texture();
char const* placeholder_texture_resource_class();
char const* modulated_texture_resource_class();
std::shared_ptr<Texture> placeholder_texture();
std::shared_ptr<Texture> load_modulated_texture(JobState& job, FilePath const& path, bool converts_height_to_normals, TextureFlag const* flags,
                                                FilePath const* second_path, bool uses_second_alpha_channel, bool inverts_alpha, float exponent);
char const* combined_texture_resource_class();
std::shared_ptr<Texture> load_combined_texture(JobState& job, std::int32_t source_count, CombinedTextureSource const* sources, PixelFormat type,
                                               TextureFlag const* flags, TextureLoadOptions const* options);
std::shared_ptr<Texture> load_colored_texture(JobState& job, std::uint32_t color, FilePath const& path, TextureFlag const* flags,
                                              std::int32_t with_alpha);
std::shared_ptr<Texture> load_bump_texture(JobState& job, FilePath const& path, BumpTextureOption options, PixelFormat format, TextureFlag const* flags,
                                           float scale);
char const* bump_texture_resource_type();
char const* colored_texture_resource_type();
char const* cube_map_resource_type();
char const* cube_map_faces_resource_type();
std::shared_ptr<Texture> load_cube_map_texture(JobState& job, FilePath const& path, PixelFormat texture_type, TextureFlag* flags);
std::shared_ptr<Texture> load_cube_map_faces_texture(JobState& job, FilePath const* faces, PixelFormat texture_type, TextureFlag* flags);
char const* radial_falloff_resource_class();
char const* random_noise_resource_class();
std::shared_ptr<Texture> radial_falloff_texture();
std::shared_ptr<Texture> random_noise_texture();
}

template <>
inline constexpr bool is_flag_enum<engine::BumpTextureOption> = true;
