#include "engine/texture_load_options.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/dds_file.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/job_state.hpp"
#include "engine/string_tools.hpp"
#include "engine/material.hpp"
#include "engine/ref_object.hpp"
#include "engine/render_targets.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/shared_resource.hpp"
#include "engine/texture_creation.hpp"
#include "engine/texture_image_levels.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace engine {
bool load_texture_levels(JobState& job, FilePath const& path, PixelFormat texture_format, TextureFlag* flags, TextureLoadOptions const* options,
                         bool parallel, TextureImageLevels& levels, IntrusivePointer<RefObject>* reference, TextureFlag* texture_flags) {
    auto extension = path.extension();
    to_lower(extension);
    if (extension == ".dds") {
        auto const file = job.open_file(path, false);
        if (file == nullptr) {
            return false;
        }
        DDSFile loaded;
        auto* const dds = &loaded;
        auto result = false;
        if (auto const code = dds->load(file.get()); code != 0) {
            job.add_load_error(create_invalid_format_error(path, "Cannot load DDS-File", code));
        } else if (dds->type != DDSTextureType::two_dimensional) {
            job.add_load_error(create_invalid_format_error(path, "DDS-File is not a 2D texture", static_cast<std::int32_t>(dds->type)));
        } else {
            dds->prepare_images();
            auto copied_flags = *flags;
            create_2d_texture_image_from_dds(true, dds, 0, texture_format, &copied_flags, &levels, texture_flags);
            result = true;
        }
        return result;
    }
    auto bitmap = load_bitmap(job, path);
    if (bitmap.get() == nullptr) {
        return false;
    }
    if (!has_flag(*flags, keeps_bitmap_colors_flags)) {
        bitmap->reduce_to_single_color();
    }
    std::array<std::uint8_t, 8> ranges = {0, 0, 0, 0, 0xff, 0xff, 0xff, 0xff};
    std::array<Bitmap*, 1> const bitmaps = {bitmap.get()};
    options->measure_channel_ranges(ranges, 1, bitmaps.data());
    options->apply_channel_mix(ranges, bitmap.get());
    auto const size = bitmap->size;
    auto copied_flags = *flags;
    create_2d_texture_image_from_bitmap(false, &size, PixelFormat::rgba8, reinterpret_cast<std::uint8_t const*>(bitmap->pixels.get()), size.width,
                                        texture_format, &copied_flags, parallel, &levels, texture_flags);
    reference->reset(bitmap.release_ownership());
    return true;
}

std::shared_ptr<Texture> create_texture_from_bitmap(Bitmap* bitmap, PixelFormat texture_format, TextureFlag const* flags) {
    ASSERT(bitmap != nullptr);
    auto const size = bitmap->size;
    auto requested_flags = *flags;
    return create_bitmap_texture(&size, texture_format, &requested_flags, PixelFormat::rgba8, bitmap->pixels.get(), size.width);
}

std::shared_ptr<Texture> create_bitmap_texture(BitmapSize const* size, PixelFormat texture_format, TextureFlag const* flags, PixelFormat bitmap_format,
                                               void const* bitmap_data, std::int32_t pitch) {
    ASSERT(bitmap_data != nullptr);
    TextureImageLevels levels;
    TextureFlag texture_flags = {};
    auto requested_flags = *flags;
    create_2d_texture_image_from_bitmap(false, size, bitmap_format, static_cast<std::uint8_t const*>(bitmap_data), pitch, texture_format,
                                        &requested_flags, true, &levels, &texture_flags);
    auto const created_flags = texture_flags;
    auto texture = levels.create_texture(&created_flags, 0);
    return texture;
}

std::shared_ptr<Texture> load_texture(JobState& job, FilePath const& path, PixelFormat type, TextureFlag* flags, TextureLoadOptions const* options) {
    SharedResourceKey key;
    if (path.text.empty()) {
        Tools::intern_error("Empty path");
    }
    auto const& load_options = options == nullptr ? default_texture_load_options : *options;
    auto const settings = shared_resource_key_data(*flags, type, load_options);
    std::shared_ptr<Texture> result;
    if (build_resource_key(job, key, texture_resource_type(), settings.size(), settings.data(), path)) {
        result = get_shared_texture(key);
        if (result == nullptr) {
            TextureImageLevels levels;
            IntrusivePointer<RefObject> reference;
            TextureFlag texture_flags = {};
            auto load_flags = *flags;
            if (load_texture_levels(job, path, type, &load_flags, &load_options, true, levels, &reference, &texture_flags)) {
                auto const created_flags = texture_flags;
                result = levels.create_texture(&created_flags, 0);
                if (result != nullptr) {
                    register_shared_resource(key, result);
                }
            }
            reference.reset();
        }
    }
    return result;
}
}
