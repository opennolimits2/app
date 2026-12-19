#include "engine/texture_creation.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/bitmap_conversion.hpp"
#include "engine/engine_option.hpp"
#include "engine/graph_tools_bitmap.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/shared_resource.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>

namespace engine {

namespace {

constexpr std::int32_t COMPRESSED_MINIMUM_SIZE = 4;

std::int32_t clamped_size(std::int32_t scaled, std::int32_t minimum, std::int32_t original) {
    auto const raised = scaled > minimum ? scaled : minimum;
    return raised < original ? raised : original;
}

std::int32_t limited_size(std::int32_t value, std::int32_t maximum) {
    if (value > 1) {
        return value < maximum ? value : maximum;
    }
    return 1;
}

bool is_block_aligned(std::int32_t value) {
    return value >= 4 && (value & 3) == 0;
}

void resize(BitmapSize size, TextureFlag flags, std::int32_t minimum, BitmapSize* out_size) {
    auto const divisor = texture_size_divisor_value();
    auto width = clamped_size(size.width / divisor, minimum, size.width);
    auto height = clamped_size(size.height / divisor, minimum, size.height);
    if (!has_flag(flags, TextureFlag::render_target | TextureFlag::streaming)) {
        width = static_cast<std::int32_t>(std::bit_floor(static_cast<std::uint32_t>(width)));
        height = static_cast<std::int32_t>(std::bit_floor(static_cast<std::uint32_t>(height)));
    }
    *out_size = {.width = width, .height = height};
}

}

void select_texture_format_and_size(BitmapSize size, PixelFormat format, TextureFlag flags, PixelFormat requested_format, BitmapSize* out_size,
                                    PixelFormat* out_format, TextureFlag* out_flags) {
    *out_format = format;
    *out_flags = flags;
    *out_size = size;
    auto const texture_flags = *out_flags;
    auto const configured_minimum = std::max(texture_minimum_size_value(), 1);
    auto const compressed_minimum = static_cast<std::uint32_t>(configured_minimum) > COMPRESSED_MINIMUM_SIZE ? configured_minimum
                                                                                                            : COMPRESSED_MINIMUM_SIZE;
    if (requested_format == PixelFormat::dxt5 || requested_format == PixelFormat::dxt3) {
        *out_format = requested_format;
    } else if (requested_format == PixelFormat::dxt1) {
        *out_format = *out_format == PixelFormat::rgba8 ? PixelFormat::dxt1a : PixelFormat::dxt1;
    } else {
        auto const current = *out_format;
        auto target = PixelFormat::none;
        switch (current) {
        case PixelFormat::r8:
            target = PixelFormat::bc4;
            break;
        case PixelFormat::rg8:
            target = PixelFormat::bc5;
            break;
        case PixelFormat::rgbx8:
            target = PixelFormat::dxt1;
            break;
        case PixelFormat::rgba8:
            target = PixelFormat::dxt5;
            break;
        default:
            break;
        }
        if (!has_flag(texture_flags, TextureFlag::no_compress) && target != PixelFormat::none && texture_compression_mode() != TextureCompressionMode::disabled) {
            *out_format = target;
            if (!has_flag(texture_flags, TextureFlag::no_resize)) {
                resize(size, texture_flags, compressed_minimum, out_size);
            }
        } else if (static_cast<std::uint32_t>(current) - static_cast<std::uint32_t>(PixelFormat::dxt1) < 6) {
            if (!has_flag(texture_flags, TextureFlag::no_resize)) {
                resize(size, texture_flags, compressed_minimum, out_size);
            }
        } else if (!has_flag(texture_flags, TextureFlag::no_resize)) {
            resize(size, texture_flags, configured_minimum, out_size);
        }
    }
    std::int32_t maximum = 0;
    Renderer::instance()->get_integer(
        has_flag(texture_flags, TextureFlag::cube_map) ? RendererInteger::maximum_cube_map_size : RendererInteger::maximum_texture_size, &maximum);
    *out_size = {.width = limited_size(out_size->width, maximum), .height = limited_size(out_size->height, maximum)};
    auto keep_block_formats = false;
    auto keep_all = false;
    if (Renderer::instance()->get_boolean(RendererBoolean::s3tc_compression)) {
        auto const width = out_size->width;
        auto const height = out_size->height;
        if (is_block_aligned(width) && is_block_aligned(height) && std::has_single_bit(static_cast<std::uint32_t>(width)) && std::has_single_bit(static_cast<std::uint32_t>(height))) {
            keep_all = Renderer::instance()->get_boolean(RendererBoolean::red_green_textures);
            keep_block_formats = true;
        }
    }
    if (!keep_all) {
        auto const format_before_fallback = *out_format;
        if (!keep_block_formats && (format_before_fallback == PixelFormat::dxt3 || format_before_fallback == PixelFormat::dxt5)) {
            *out_format = PixelFormat::rgba8;
        } else if (!keep_block_formats && format_before_fallback == PixelFormat::dxt1a) {
            if (has_flag(texture_flags, TextureFlag::srgb)) {
                *out_format = PixelFormat::rgba8;
            } else {
                *out_format = Renderer::instance()->get_boolean(RendererBoolean::bgr5a1_textures) ? PixelFormat::bgr5a1 : PixelFormat::rgba8;
            }
        } else if (!keep_block_formats && format_before_fallback == PixelFormat::dxt1) {
            if (has_flag(texture_flags, TextureFlag::srgb)) {
                *out_format = PixelFormat::rgbx8;
            } else {
                *out_format = Renderer::instance()->get_boolean(RendererBoolean::bgr5x1_textures) ? PixelFormat::bgr5x1 : PixelFormat::rgbx8;
            }
        } else if (format_before_fallback == PixelFormat::bc4) {
            *out_format = PixelFormat::r8;
        } else if (format_before_fallback == PixelFormat::bc5) {
            *out_format = PixelFormat::rg8;
        }
    }
    if (!has_flag(*out_flags, TextureFlag::mipmaps | TextureFlag::automatic_mipmaps)) {
        *out_flags &= ~texture_filter_flags;
    }
}

namespace {

constexpr std::int32_t COVERAGE_PIXEL_STRIDE = 4;
constexpr std::int32_t FLOAT_CHANNELS = 4;
constexpr std::int32_t FLOAT_BYTES = 4;

constexpr std::array<std::int32_t, 6> COMPRESSED_BLOCK_SHIFTS = {3, 3, 4, 4, 3, 4};

struct FreeAlignedMemory {
    void operator()(void* memory) const {
        free_aligned_memory(memory);
    }
};

using AlignedFloats = std::unique_ptr<float, FreeAlignedMemory>;
using AlignedPixels = std::unique_ptr<std::uint8_t, FreeAlignedMemory>;

struct ConvertedTextureImageLevels {
    TextureImageLevels levels;

    ConvertedTextureImageLevels() = default;
    ConvertedTextureImageLevels(ConvertedTextureImageLevels const&) = delete;
    ConvertedTextureImageLevels& operator=(ConvertedTextureImageLevels const&) = delete;
};

bool is_rgba8_or_bgra8(PixelFormat format) {
    return format == PixelFormat::rgba8 || format == PixelFormat::bgra8;
}

std::uint64_t signed_data_size(std::int32_t row_bytes, std::int32_t rows) {
    return static_cast<std::uint64_t>(static_cast<std::int64_t>(row_bytes * rows));
}

std::uint64_t widened_size(std::int32_t count, std::int64_t element_bytes) {
    return static_cast<std::uint64_t>(static_cast<std::int64_t>(count) * element_bytes);
}

void apply_level_filters(TextureFlag bitmap_flags, TextureImage* image) {
    if (has_flag(bitmap_flags, TextureFlag::blur)) {
        image->blur_image();
    }
    if (has_flag(bitmap_flags, TextureFlag::fill_border_color | TextureFlag::fill_border_alpha)) {
        image->fill_image_border(has_flag(bitmap_flags, TextureFlag::fill_border_color), has_flag(bitmap_flags, TextureFlag::fill_border_alpha));
    }
}

struct DDSPixelLayout {
    PixelFormat format = PixelFormat::rgba8;
    std::int32_t bytes_per_pixel = 4;
    bool decoded = true;
    bool block_compressed = false;
};

DDSPixelLayout compressed_or_decoded(PixelFormat compressed_format) {
    if (Renderer::instance()->get_boolean(RendererBoolean::s3tc_compression)) {
        return {.format = compressed_format, .bytes_per_pixel = 0, .decoded = false, .block_compressed = true};
    }
    return {};
}

}

void TextureImageLevels::scale_single_dds_level(BitmapSize selected_size) {
    auto const* source = levels[0].get();
    auto scaled = std::make_unique<TextureImage>();
    scaled->copy_data(widened_size(selected_size.height * selected_size.width, 4), nullptr);
    auto const source_format = source->format;
    if (source_format == PixelFormat::dxt1 || source_format == PixelFormat::dxt3 || source_format == PixelFormat::dxt5) {
        scaled->format = PixelFormat::rgba8;
        scaled->size = selected_size;
        scaled->pitch = selected_size.width * 4;
        auto const pixel_count = selected_size.height * selected_size.width;
        AlignedPixels decoded;
        if (pixel_count != 0) {
            decoded.reset(static_cast<std::uint8_t*>(allocate_aligned_memory(widened_size(pixel_count, 4))));
        }
        auto decode_format = DDSFormat::dxt1;
        if (source->format == PixelFormat::dxt3) {
            decode_format = DDSFormat::dxt3;
        } else if (source->format == PixelFormat::dxt5) {
            decode_format = DDSFormat::dxt5;
        }
        decode_dds_image(decode_format, &source->size, source->data_size, source->data(), decoded.get());
        GraphTools::scale_image(static_cast<std::uint32_t>(source->size.width), static_cast<std::uint32_t>(source->size.height), 0,
                                reinterpret_cast<std::uint32_t const*>(decoded.get()), static_cast<std::uint32_t>(selected_size.width),
                                static_cast<std::uint32_t>(selected_size.height), 0, scaled->stored_pixels(), false, false, true);
    } else if (is_rgba8_or_bgra8(source_format)) {
        scaled->format = source_format;
        scaled->size = selected_size;
        scaled->pitch = selected_size.width * 4;
        GraphTools::scale_image(static_cast<std::uint32_t>(source->size.width), static_cast<std::uint32_t>(source->size.height), source->pitch / 4,
                                source->pixels(), static_cast<std::uint32_t>(selected_size.width), static_cast<std::uint32_t>(selected_size.height), 0,
                                scaled->stored_pixels(), source->format == PixelFormat::bgra8, false, true);
    }
    remove(0);
    add(std::move(scaled));
}

std::int32_t compute_pitch_width_bytes_for_tc_format(PixelFormat format, std::int32_t width) {
    auto const index = static_cast<std::uint32_t>(format) - static_cast<std::uint32_t>(PixelFormat::dxt1);
    if (index >= COMPRESSED_BLOCK_SHIFTS.size()) {
        std::array<char, 0x100> message = {};
        auto const name = pixel_format_name(format);
        std::snprintf(message.data(), message.size(), "computePitchWidthBytesForTCFormat: Unsupported format: %s", name.c_str());
        throw_runtime_exception(message.data());
    }
    auto const blocks = (width + 3) / 4;
    return (blocks > 1 ? blocks : 1) << COMPRESSED_BLOCK_SHIFTS[index];
}

void create_2d_texture_image_from_bitmap(bool copy_bitmap_data, BitmapSize const* bitmap_size, PixelFormat bitmap_image_format,
                                         std::uint8_t const* bitmap_image_data, std::int32_t bitmap_pitch_width_pixels, PixelFormat texture_format,
                                         TextureFlag* flags, bool parallel, TextureImageLevels* images, TextureFlag* texture_flags) {
    ASSERT(bitmap_pitch_width_pixels != 0);
    auto const bitmap_flags = *flags;
    auto requested_flags = bitmap_flags;
    auto format = texture_format;
    if (bitmap_image_data != nullptr && is_rgba8_or_bgra8(bitmap_image_format) && has_flag(bitmap_flags, TextureFlag::analyze_alpha)) {
        *flags = bitmap_flags & ~(TextureFlag::binary_alpha | TextureFlag::translucent_alpha);
        auto const alpha = GraphTools::alpha_type(bitmap_size->width, bitmap_size->height, reinterpret_cast<std::uint32_t const*>(bitmap_image_data),
                                                  bitmap_pitch_width_pixels);
        format = PixelFormat::rgba8;
        if (alpha == AlphaType::binary) {
            *flags |= TextureFlag::binary_alpha;
        } else if (alpha == AlphaType::translucent) {
            *flags |= TextureFlag::translucent_alpha;
        } else {
            format = PixelFormat::rgbx8;
        }
        requested_flags = *flags;
    }
    BitmapSize selected_size;
    auto selected_format = PixelFormat::none;
    select_texture_format_and_size(*bitmap_size, format, requested_flags, bitmap_image_format, &selected_size, &selected_format, texture_flags);
    auto const resulting_flags = *texture_flags;
    auto const srgb = has_flag(resulting_flags, TextureFlag::srgb) || has_flag(bitmap_flags, TextureFlag::srgb_scaling);
    auto mipmap_levels = 1;
    auto alpha_coverage_requested = false;
    auto const largest = selected_size.width > selected_size.height ? selected_size.width : selected_size.height;
    if (has_flag(resulting_flags, TextureFlag::mipmaps) && static_cast<std::uint32_t>(largest) >= 2) {
        alpha_coverage_requested = has_flag(bitmap_flags, TextureFlag::alpha_coverage);
        mipmap_levels = static_cast<std::int32_t>(std::bit_width(static_cast<std::uint32_t>(largest)));
    } else {
        *texture_flags = resulting_flags & ~TextureFlag::mipmaps;
    }
    auto const scalable = is_rgba8_or_bgra8(bitmap_image_format);
    auto const resized = selected_size.width != bitmap_size->width || selected_size.height != bitmap_size->height;
    std::int32_t bytes_per_pixel = 0;
    switch (bitmap_image_format) {
    case PixelFormat::luminance16:
    case PixelFormat::r16:
        bytes_per_pixel = 2;
        break;
    case PixelFormat::rgba8:
    case PixelFormat::bgra8:
    case PixelFormat::r32_float:
        bytes_per_pixel = 4;
        break;
    case PixelFormat::rgba32_float:
        bytes_per_pixel = 16;
        break;
    default:
        throw_runtime_exception("create2DTextureImageFromBitmap: Unsupported imageformat");
    }
    auto const alpha_coverage = bitmap_image_data != nullptr && scalable && alpha_coverage_requested;
    auto target_coverage = 0.0f;
    if (alpha_coverage) {
        ASSERT(mipmap_levels >= 2);
        ASSERT(bitmap_image_data != nullptr);
        ASSERT(scalable);
        target_coverage = BitmapConversion::coverage(bitmap_image_data, bitmap_size->width, bitmap_size->height,
                                                     bytes_per_pixel * bitmap_pitch_width_pixels, COVERAGE_PIXEL_STRIDE, 3,
                                                     0x80);
    }
    auto image = std::make_unique<TextureImage>();
    auto const filtered = resized || has_flag(bitmap_flags, TextureFlag::fill_border_color | TextureFlag::fill_border_alpha | TextureFlag::blur |
                                                            TextureFlag::fix_zero_alpha);
    if (!filtered) {
        auto const row_bytes = bytes_per_pixel * bitmap_pitch_width_pixels;
        auto const data_size = signed_data_size(row_bytes, bitmap_size->height);
        if (copy_bitmap_data) {
            image->copy_data(data_size, bitmap_image_data);
        } else {
            image->reference_data(data_size, bitmap_image_data);
        }
        image->format = bitmap_image_format;
        image->size = *bitmap_size;
        image->pitch = row_bytes;
    } else {
        if (!scalable) {
            throw_runtime_exception("create2DTextureImageFromBitmap: Unsupported imageformat for scaling");
        }
        auto const row_bytes = bytes_per_pixel * selected_size.width;
        image->copy_data(signed_data_size(row_bytes, selected_size.height), nullptr);
        image->size = selected_size;
        image->format = bitmap_image_format;
        image->pitch = row_bytes;
        GraphTools::scale_image(static_cast<std::uint32_t>(bitmap_size->width), static_cast<std::uint32_t>(bitmap_size->height),
                                bitmap_pitch_width_pixels, reinterpret_cast<std::uint32_t const*>(bitmap_image_data),
                                static_cast<std::uint32_t>(selected_size.width), static_cast<std::uint32_t>(selected_size.height), row_bytes / 4,
                                image->stored_pixels(), bitmap_image_format == PixelFormat::bgra8, srgb, true);
        apply_level_filters(bitmap_flags, image.get());
        if (has_flag(bitmap_flags, TextureFlag::fix_zero_alpha)) {
            fix_zero_alpha(has_flag(*flags, TextureFlag::alpha_coverage), !srgb, &image->size, image->pitch / 4, image->stored_pixels());
        }
    }
    images->clear();
    images->add(std::move(image));
    if (mipmap_levels >= 2) {
        if (!scalable) {
            throw_runtime_exception("create2DTextureImageFromBitmap: Unsupported imageformat for mipmap compute");
        }
        auto const* base = images->levels[0].get();
        auto width = base->size.width;
        auto height = base->size.height;
        AlignedFloats buffer;
        auto const dithered = alpha_coverage && target_coverage > 0.0f;
        for (std::int32_t level = 0; level != mipmap_levels - 1; ++level) {
            auto const level_width = std::max(width / 2, 1);
            auto const level_height = std::max(height / 2, 1);
            if (level != 0) {
                if (dithered) {
                    BitmapConversion::dither_alpha(width, height, buffer.get(), level);
                }
                BitmapConversion::halve_float(width, height, buffer.get(), level_width, level_height, buffer.get());
            } else if (dithered) {
                ASSERT(buffer == nullptr);
                buffer.reset(static_cast<float*>(allocate_aligned_memory(widened_size(height * width * FLOAT_CHANNELS, FLOAT_BYTES))));
                BitmapConversion::convert_8888_to_float(base->data(), width, height, base->pitch / 4, buffer.get(), srgb);
                BitmapConversion::dither_alpha(width, height, buffer.get(), 0);
                BitmapConversion::halve_float(width, height, buffer.get(), level_width, level_height, buffer.get());
            } else {
                ASSERT(buffer == nullptr);
                auto const float_count = static_cast<std::uint32_t>(level_width * level_height * FLOAT_CHANNELS);
                buffer.reset(static_cast<float*>(allocate_aligned_memory(static_cast<std::size_t>(float_count) * FLOAT_BYTES)));
                BitmapConversion::convert_8888_to_float_scaled(base->data(), width, height, base->pitch / 4, buffer.get(), level_width, level_height,
                                                               srgb);
            }
            auto mipmap = std::make_unique<TextureImage>();
            mipmap->copy_data(static_cast<std::uint64_t>(static_cast<std::uint32_t>(level_width * level_height)) * 4, nullptr);
            mipmap->format = base->format;
            mipmap->size = {.width = level_width, .height = level_height};
            mipmap->pitch = level_width * 4;
            if (dithered) {
                BitmapConversion::convert_float_to_8888_alpha_tested(level_width, level_height, buffer.get(), mipmap->stored_data(), level_width, srgb,
                                                                     target_coverage);
            } else {
                BitmapConversion::convert_float_to_8888(level_width, level_height, buffer.get(), mipmap->stored_data(), level_width, srgb);
            }
            apply_level_filters(bitmap_flags, mipmap.get());
            images->add(std::move(mipmap));
            width = level_width;
            height = level_height;
        }
    }
    ConvertedTextureImageLevels converted;
    auto const level_count = images->count;
    if (level_count < 1 || images->levels[0]->format == selected_format) {
        return;
    }
    auto const source_format = images->levels[0]->format;
    for (std::int32_t index = 0; index < level_count; ++index) {
        auto const* source = images->levels[static_cast<std::size_t>(index)].get();
        auto output = std::make_unique<TextureImage>();
        convert_image_formats(source_format, source->size.width, source->size.height, selected_format, source->data(), source->pitch,
                              source->data_size, output.get(), parallel);
        converted.levels.add(std::move(output));
    }
    for (std::int32_t index = 0; index < level_count; ++index) {
        auto const* source = converted.levels.levels[static_cast<std::size_t>(index)].get();
        auto* destination = images->levels[static_cast<std::size_t>(index)].get();
        if (source->data() != destination->data()) {
            destination->copy_data(source->data_size, source->data());
        }
        destination->format = source->format;
        destination->size = source->size;
        destination->pitch = source->pitch;
    }
}

void create_2d_texture_image_from_dds(bool copy_dds_data, DDSFile const* dds, std::int32_t image_index, PixelFormat texture_format, TextureFlag* flags,
                                      TextureImageLevels* images, TextureFlag* texture_flags) {
    auto selected_format = PixelFormat::none;
    *texture_flags = {};
    images->clear();
    if (static_cast<std::int32_t>(dds->images.size()) <= image_index) {
        return;
    }
    auto const dds_format = dds->format;
    if (dds_format == DDSFormat::none || dds_format > DDSFormat::red_green) {
        leveled_log()(LogLevel::warning, "%s\n", "Unknown DDS pixel format");
        return;
    }
    DDSPixelLayout layout;
    switch (dds_format) {
    case DDSFormat::bgra8:
        layout = {.format = PixelFormat::bgra8, .bytes_per_pixel = 4, .decoded = false, .block_compressed = false};
        break;
    case DDSFormat::dxt1:
        layout = compressed_or_decoded(PixelFormat::dxt1);
        break;
    case DDSFormat::dxt3:
        layout = compressed_or_decoded(PixelFormat::dxt3);
        break;
    case DDSFormat::dxt5:
        layout = compressed_or_decoded(PixelFormat::dxt5);
        break;
    case DDSFormat::luminance_alpha:
        if (!core_profile_context()) {
            layout = {.format = PixelFormat::luminance8_alpha8, .bytes_per_pixel = 2, .decoded = false, .block_compressed = false};
        }
        break;
    case DDSFormat::red_green:
        if (core_profile_context() && Renderer::instance()->get_boolean(RendererBoolean::red_green_textures)) {
            layout = {.format = PixelFormat::bc5, .bytes_per_pixel = 0, .decoded = false, .block_compressed = true};
        }
        break;
    default:
        break;
    }
    BitmapSize selected_size;
    auto const dds_size = BitmapSize{.width = dds->width, .height = dds->height};
    auto requested_flags = *flags;
    if (!has_flag(requested_flags, TextureFlag::mipmaps) || !dds->has_complete_mipmaps()) {
        requested_flags = *flags & ~TextureFlag::mipmaps;
        *flags = requested_flags;
    }
    select_texture_format_and_size(dds_size, texture_format, requested_flags, layout.format, &selected_size, &selected_format, texture_flags);
    auto const resulting_flags = *texture_flags;
    auto const* image = dds->image(static_cast<std::size_t>(image_index));
    auto const mipmap_count = dds->mipmap_count;
    auto const single_level = mipmap_count < 1 ? mipmap_count : 1;
    auto const level_count = !has_flag(resulting_flags, TextureFlag::mipmaps) ? single_level : mipmap_count;
    for (std::int32_t level = 0; level < level_count; ++level) {
        auto const& source = image->levels[static_cast<std::size_t>(level)];
        auto level_image = std::make_unique<TextureImage>();
        if (layout.decoded) {
            level_image->copy_data(widened_size(source.size.height * source.size.width, 4), nullptr);
            level_image->format = PixelFormat::rgba8;
            level_image->size = source.size;
            level_image->pitch = source.size.width * 4;
            decode_dds_image(dds->format, &source.size, source.data_size, source.data, level_image->stored_data());
        } else {
            if (copy_dds_data) {
                level_image->copy_data(source.data_size, source.data);
            } else {
                level_image->reference_data(source.data_size, source.data);
            }
            auto const pitch = layout.block_compressed ? compute_pitch_width_bytes_for_tc_format(layout.format, source.size.width)
                                                       : source.size.width * layout.bytes_per_pixel;
            level_image->format = layout.format;
            level_image->size = source.size;
            level_image->pitch = pitch;
        }
        images->add(std::move(level_image));
    }
    if (selected_size.width == dds_size.width && selected_size.height == dds_size.height) {
        return;
    }
    auto remaining = images->count;
    if (remaining < 2) {
        images->scale_single_dds_level(selected_size);
        return;
    }
    while (true) {
        auto const* first = images->levels[0].get();
        if (first->size.width <= selected_size.width && first->size.height <= selected_size.height) {
            return;
        }
        images->remove(0);
        --remaining;
        if (remaining == 0) {
            return;
        }
    }
}

std::string pixel_format_name(PixelFormat format) {
    constexpr std::array NAMES = {"none",      "LUMINANCE8",   "LUMINANCE8_ALPHA8", "LUMINANCE16",   "R8",           "RG8",          "R16",
                                  "BGR5X1",    "BGR5A1",       "RGBX8",             "RGBA8",         "BGRA8",        "RGB10A2",      "RG16_FLOAT",
                                  "RGBA16_FLOAT", "R32_FLOAT", "RG32_FLOAT",        "RGBA32_FLOAT",  "DEPTH16",      "DEPTH24",      "DEPTH32_FLOAT",
                                  "DEPTH24_STENCIL8", "DXT1",  "DXT1A",             "DXT1",          "DXT5",         "BC4",          "BC5"};
    std::string name;
    auto const index = static_cast<std::uint32_t>(format);
    if (index >= NAMES.size()) {
        return std::to_string(static_cast<std::int32_t>(index));
    }
    name.assign(NAMES[index]);
    return name;
}

bool core_profile_context() {
    return RendererStaticFlags::instance().core_profile_context;
}

}
