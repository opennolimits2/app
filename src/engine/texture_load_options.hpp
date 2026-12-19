#pragma once

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/pixel_format.hpp"
#include "engine/shared_resource.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/texture_flag.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace engine {

struct DateTime;
struct JobState;
struct RefObject;
struct Texture;
struct TextureImageLevels;

struct TextureLoadOptions {
    std::array<std::uint8_t, 12> values{};

    void measure_channel_ranges(std::array<std::uint8_t, 8>& ranges, std::int32_t count, Bitmap* const* bitmaps) const;
    void apply_channel_mix(std::array<std::uint8_t, 8>& ranges, Bitmap* bitmap) const;
    std::uint32_t mix_channels(std::array<std::uint8_t, 8> const& ranges, std::int32_t count, std::uint32_t const* words) const;
};

inline constexpr TextureLoadOptions default_texture_load_options = {.values = {2, 0, 0, 3, 0, 0, 4, 0, 0, 5, 0, 0}};

char const* texture_resource_type();
bool build_resource_key(JobState& job, SharedResourceKey& key, char const* type, std::size_t size, void const* data, FilePath const& path);
bool build_multi_path_resource_key(JobState& job, SharedResourceKey& key, char const* type, std::size_t size, void const* data,
                                   FilePath const* const* paths, std::int32_t path_count);
bool resource_identifier(JobState& job, std::string& text, FilePath const& path);
bool load_texture_levels(JobState& job, FilePath const& path, PixelFormat texture_format, TextureFlag* flags, TextureLoadOptions const* options,
                         bool parallel, TextureImageLevels& levels, IntrusivePointer<RefObject>* reference, TextureFlag* texture_flags);
std::shared_ptr<Texture> create_texture_from_bitmap(Bitmap* bitmap, PixelFormat texture_format, TextureFlag const* flags);
std::shared_ptr<Texture> create_bitmap_texture(BitmapSize const* size, PixelFormat texture_format, TextureFlag const* flags, PixelFormat bitmap_format,
                                               void const* bitmap_data, std::int32_t pitch);

}
