#include "engine/dds_bitmap_loader_and_saver.hpp"

#include "engine/color.hpp"
#include "engine/dds_file.hpp"
#include "engine/dds_image_level.hpp"
#include "engine/intern/shared_const_memory_file.hpp"
#include "engine/shared_const_memory_blob.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace engine {
namespace {
constexpr std::int32_t status_unsupported_type = -1;

constexpr std::int32_t status_no_images = -2;

constexpr std::int32_t status_invalid_dimensions = -3;

constexpr std::int32_t status_decode_failed = -4;

constexpr std::int32_t status_save_no_pixels = -1;

constexpr std::int32_t status_save_invalid_mode = -2;

constexpr std::int32_t status_save_failed = -3;
}

std::int32_t DDSBitmapLoaderAndSaver::load(std::uint8_t const* data, std::size_t size, Bitmap* bitmap) const {
    bitmap->clear();
    auto const blob = Tools::wrap_shared_const_memory_blob(data, size);
    IntrusivePointer<File> file;
    {
        FilePath const no_path;
        file = intern::SharedConstMemoryFile::create(blob.get(), no_path);
    }
    DDSFile loaded;
    auto* const dds = &loaded;
    auto const status = dds->load(file.get());
    if (status != 0) {
        return status >= 0 ? -status : status;
    }
    if (dds->type != DDSTextureType::two_dimensional && dds->type != DDSTextureType::cube_map) {
        return status_unsupported_type;
    }
    if (static_cast<std::int32_t>(dds->images.size()) < 1) {
        return status_no_images;
    }
    auto const mipmap_count = dds->mipmap_count;
    dds->prepare_images();
    auto const* const image = dds->image(0);
    if (dds->width < 1) {
        return status_invalid_dimensions;
    }
    if (dds->height < 1) {
        return status_invalid_dimensions;
    }
    if (mipmap_count < 1) {
        return status_invalid_dimensions;
    }
    auto const& level = image->levels[0];
    bitmap->set_size(level.size);
    auto const decoded = decode_dds_image(dds->format, &level.size, level.data_size, level.data, reinterpret_cast<std::uint8_t*>(bitmap->pixels.get()));
    return decoded ? 0 : status_decode_failed;
}

std::int32_t DDSBitmapLoaderAndSaver::save(File* file, Bitmap* bitmap, BitmapSaveLayout layout, std::uint8_t) {
    auto const width = bitmap->size.width;
    auto const height = bitmap->size.height;
    if (width == 0 || height == 0) {
        return status_save_no_pixels;
    }
    DDSFile dds;
    std::int32_t result = status_save_invalid_mode;
    if (layout == BitmapSaveLayout::rgb || layout == BitmapSaveLayout::rgba) {
        auto const has_alpha = layout == BitmapSaveLayout::rgba;
        auto owner = std::make_unique<DDSImage>();
        auto const format = has_alpha ? DDSFormat::bgra8 : DDSFormat::bgr8;
        auto const pixel_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(height) * static_cast<std::uint32_t>(width));
        auto const four_byte_size = static_cast<std::int64_t>(pixel_count) * 4;
        auto const three_byte_size = static_cast<std::int64_t>(pixel_count) * 3;
        auto const data_size = static_cast<std::uint64_t>(has_alpha ? four_byte_size : three_byte_size);
        owner->owned_data.resize(data_size);
        auto* const data = owner->owned_data.data();
        auto const* source = bitmap->pixels.get();
        auto const count = static_cast<std::uint64_t>(static_cast<std::int64_t>(pixel_count));
        if (pixel_count != 0) {
            auto const output_stride = has_alpha ? 4 : 3;
            for (std::uint64_t index = 0; index < count; ++index) {
                auto* const output = data + index * output_stride;
                PackedColor const input{.channels = source[index]};
                output[0] = input.blue();
                output[1] = input.green();
                output[2] = input.red();
                if (has_alpha) {
                    output[3] = input.alpha();
                }
            }
        }
        owner->levels[0].data = owner->owned_data.data();
        owner->levels[0].data_size = data_size;
        owner->levels[0].size = bitmap->size;
        dds.width = width;
        dds.height = height;
        dds.mipmap_count = 1;
        dds.type = DDSTextureType::two_dimensional;
        dds.format = format;
        dds.images.push_back(std::move(owner));
        dds.prepare_images();
        result = dds.save(file) ? 0 : status_save_failed;
    }
    return result;
}

char const* DDSBitmapLoaderAndSaver::extension() const {
    return ".dds";
}
}
