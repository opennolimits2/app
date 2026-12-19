#include "engine/engine_textures.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/color.hpp"
#include "engine/dds_file.hpp"
#include "engine/engine_option.hpp"
#include "engine/job_messages.hpp"
#include "engine/error_object.hpp"
#include "engine/job_state.hpp"
#include "engine/csv_helper.hpp"
#include "engine/log_function.hpp"
#include "engine/parser_reference.hpp"
#include "engine/pixel_processor.hpp"
#include "engine/renderer.hpp"
#include "engine/string_tools.hpp"
#include "engine/texture_image_levels.hpp"
#include "engine/texture_image.hpp"
#include "engine/pixel_format.hpp"
#include "engine/pseudo_number_generator_mt19937.hpp"
#include "engine/render_targets.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/shared_resource.hpp"
#include "engine/texture_creation.hpp"
#include "engine/texture_load_options.hpp"
#include "engine/texture.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
namespace {
constexpr std::int32_t RADIAL_FALLOFF_SIZE = 0x100;
constexpr TextureFlag radial_falloff_flags = clamped_texture_flags;
constexpr float RADIAL_FALLOFF_CENTER_OFFSET = 0.5f;
constexpr float RADIAL_FALLOFF_CENTER = -128.0f;
constexpr std::int32_t RANDOM_NOISE_SIZE = 0x20;
constexpr std::int32_t RANDOM_NOISE_PIXEL_COUNT = RANDOM_NOISE_SIZE * RANDOM_NOISE_SIZE;
constexpr TextureFlag random_noise_flags = TextureFlag::point_filter;
constexpr std::int32_t COMBINED_SOURCE_LIMIT = 4;
constexpr std::int32_t REFERENCE_INDEX_NONE = -1;
constexpr float PIXEL_CHANNEL_MAXIMUM = 255.0f;
constexpr std::int32_t CUBE_MAP_SIZE_LIMIT = 0x100;

constexpr BitmapSize PLACEHOLDER_SIZE = {.width = 8, .height = 1};
constexpr TextureFlag placeholder_flags = clamped_texture_flags | TextureFlag::binary_alpha;

std::uint8_t tinted_channel(std::uint32_t doubled, std::uint32_t tint) {
    auto const sum = static_cast<std::int32_t>(doubled + tint);
    auto const limited = sum < 0x1fe ? sum : 0x1fe;
    auto const raised = limited > 0xff ? limited : 0xff;
    return static_cast<std::uint8_t>(raised + 1);
}

}

std::shared_ptr<Texture> TextureImageLevels::create_cube_texture(TextureImageLevels* faces, TextureFlag* flags) {
    std::shared_ptr<Texture> result;
    auto* const renderer = Renderer::instance();
    if (renderer == nullptr) {
        return result;
    }
    *flags |= TextureFlag::cube_map;
    auto creation_flags = *flags;
    return renderer->create_texture(CUBE_SIDE_COUNT, faces, &creation_flags, 0);
}

namespace {

void apply_bump_format(Bitmap& bitmap, PixelFormat format, BumpTextureOption options) {
    auto const count = static_cast<std::int64_t>(bitmap.size.height) * bitmap.size.width;
    for (std::int64_t index = 0; index < count; ++index) {
        auto& pixel = bitmap.pixels[index];
        switch (format) {
        case PixelFormat::luminance8_alpha8: {
            auto const red = pixel & 0xff;
            pixel = ((pixel << 16) & 0xff000000) | red << 16 | red << 8 | red;
            break;
        }
        case PixelFormat::rg8:
            pixel = pixel & 0xffff;
            break;
        case PixelFormat::rgbx8: {
            PackedColor color{.channels = pixel};
            color.set_alpha(0xff);
            pixel = color.channels;
            break;
        }
        default: {
            PackedColor color{.channels = pixel};
            if (has_flag(options, BumpTextureOption::opaque_alpha)) {
                color.set_alpha(0xff);
            } else if (has_flag(options, BumpTextureOption::transparent_alpha)) {
                color.set_alpha(0);
            } else if (has_flag(options, BumpTextureOption::inverted_alpha)) {
                color.set_alpha(static_cast<std::uint8_t>((pixel >> 24) ^ 0xff));
            }
            pixel = color.channels;
            break;
        }
        }
    }
}

}

void CombinedTextureSource::apply_pixel_expression(JobState& job, Bitmap& bitmap) const {
    pixelprocessor::Program program;
    pixelprocessor::ParserReference parser;
    if (parser.parse(job, expression.c_str(), program)) {
        auto const pixel_count = static_cast<std::int64_t>(bitmap.size.height) * bitmap.size.width;
        pixelprocessor::ProgramState state;
        auto* const sampled_bitmap = &bitmap;
        pixelprocessor::PixelSampler const sampler = [sampled_bitmap, pixel_count](std::uint32_t channel, std::uint64_t index) -> Vector4<float> {
            if (channel != 0 || static_cast<std::uint64_t>(pixel_count) <= index) {
                return {};
            }
            PackedColor const pixel{.channels = sampled_bitmap->pixels[index]};
            return {.x = static_cast<float>(pixel.red()) / PIXEL_CHANNEL_MAXIMUM,
                    .y = static_cast<float>(pixel.green()) / PIXEL_CHANNEL_MAXIMUM,
                    .z = static_cast<float>(pixel.blue()) / PIXEL_CHANNEL_MAXIMUM,
                    .w = static_cast<float>(pixel.alpha()) / PIXEL_CHANNEL_MAXIMUM};
        };
        for (std::int64_t index = 0; index != pixel_count; ++index) {
            program.run(state, static_cast<std::uint64_t>(index), sampler);
            PackedColor color;
            color.set_red_fraction(state.output[0]);
            color.set_green_fraction(state.output[1]);
            color.set_blue_fraction(state.output[2]);
            color.set_alpha_fraction(state.output[3]);
            bitmap.pixels[index] = color.channels;
        }
    } else {
        std::string description;
        path.get_text(description);
        std::string message = "Error in pixel processing ";
        message.append(description);
        message.append(": ");
        message.append(parser.error_message());
        job.add_error(message.c_str());
    }
    if (!save_path.text.empty()) {
        auto const saver = create_png_bitmap_loader_and_saver(false);
        auto const extension = save_path.extension();
        saver->save_to_file(&bitmap, save_path, extension.empty(), true, UINT8_MAX);
    }
}

std::shared_ptr<Texture> white_texture() {
    return create_constant_color_texture(0xffffffffu, false);
}

std::shared_ptr<Texture> placeholder_texture() {
    ScopedSharedResourceKey scoped;
    build_shared_resource_key(scoped.key, placeholder_texture_resource_class(), 0, nullptr);
    if (auto cached = get_shared_texture(scoped.key); cached != nullptr) {
        return cached;
    }
    std::array<std::uint32_t, 8> const pixels = {0, 0, 0, 0, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff};
    TextureImageLevels levels;
    TextureFlag texture_flags = {};
    auto requested_flags = placeholder_flags;
    create_2d_texture_image_from_bitmap(false, &PLACEHOLDER_SIZE, PixelFormat::rgba8, reinterpret_cast<std::uint8_t const*>(pixels.data()),
                                        PLACEHOLDER_SIZE.width, PixelFormat::rgba8, &requested_flags, true, &levels, &texture_flags);
    auto const created_flags = texture_flags;
    auto result = levels.create_texture(&created_flags, 0);
    if (result != nullptr) {
        register_shared_resource(scoped.key, result);
    }
    return result;
}

std::shared_ptr<Texture> radial_falloff_texture() {
    ScopedSharedResourceKey scoped;
    build_shared_resource_key(scoped.key, radial_falloff_resource_class(), 0, nullptr);
    if (auto cached = get_shared_texture(scoped.key); cached != nullptr) {
        return cached;
    }
    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(RADIAL_FALLOFF_SIZE) * RADIAL_FALLOFF_SIZE);
    for (std::int32_t y = 0; y < RADIAL_FALLOFF_SIZE; ++y) {
        for (std::int32_t x = 0; x < RADIAL_FALLOFF_SIZE; ++x) {
            auto const vertical = (static_cast<float>(y) + RADIAL_FALLOFF_CENTER_OFFSET) + RADIAL_FALLOFF_CENTER;
            auto const squared_vertical = vertical * vertical;
            auto const horizontal = (static_cast<float>(x) + RADIAL_FALLOFF_CENTER_OFFSET) + RADIAL_FALLOFF_CENTER;
            auto const squared_horizontal = horizontal * horizontal;
            auto const distance = std::sqrt(squared_vertical + squared_horizontal);
            auto const falloff = distance / -126.0f + 1.0f;
            auto const limited = falloff > 0 ? std::fmin(falloff, 1.0f) : 0.0f;
            auto const scaled = limited > 0 ? std::fmin(limited, 1.0f) * 255.0f : 0.0f;
            auto const value = static_cast<std::uint32_t>(static_cast<std::int32_t>(scaled)) & 0xff;
            pixels[static_cast<std::size_t>(y * RADIAL_FALLOFF_SIZE + x)] = value * 0x010101 | 0xff000000u;
        }
    }
    BitmapSize const size = {.width = RADIAL_FALLOFF_SIZE, .height = RADIAL_FALLOFF_SIZE};
    auto result = create_bitmap_texture(&size, PixelFormat::rgba8, &radial_falloff_flags, PixelFormat::rgba8, pixels.data(), RADIAL_FALLOFF_SIZE);
    if (result != nullptr) {
        register_shared_resource(scoped.key, result);
    }
    return result;
}

std::shared_ptr<Texture> random_noise_texture() {
    ScopedSharedResourceKey scoped;
    build_shared_resource_key(scoped.key, random_noise_resource_class(), 0, nullptr);
    if (auto cached = get_shared_texture(scoped.key); cached != nullptr) {
        return cached;
    }
    PseudoNumberGeneratorMT19937 generator(0x1571u);
    std::vector<std::uint32_t> pixels;
    pixels.reserve(RANDOM_NOISE_PIXEL_COUNT);
    std::array<std::uint8_t, RANDOM_NOISE_PIXEL_COUNT> distribution;
    for (std::size_t index = 0; index < distribution.size(); ++index) {
        distribution[index] = static_cast<std::uint8_t>(index);
    }
    for (auto remaining = static_cast<std::uint64_t>(distribution.size()); remaining != 0; --remaining) {
        auto const index = generator.next_integer(0, static_cast<std::int32_t>(remaining) - 1);
        ASSERT(remaining > static_cast<std::uint64_t>(static_cast<std::int64_t>(index)));
        auto const value = distribution[static_cast<std::size_t>(index)];
        if (static_cast<std::uint64_t>(index) != remaining - 1) {
            distribution[static_cast<std::size_t>(index)] = distribution[remaining - 1];
        }
        pixels.push_back(value * 0x01010101u);
    }
    BitmapSize const size = {.width = RANDOM_NOISE_SIZE, .height = RANDOM_NOISE_SIZE};
    auto const format = core_profile_context() ? PixelFormat::r8 : PixelFormat::luminance8;
    auto result = create_bitmap_texture(&size, format, &random_noise_flags, PixelFormat::rgba8, pixels.data(), RANDOM_NOISE_SIZE);
    if (result != nullptr) {
        register_shared_resource(scoped.key, result);
    }
    return result;
}

std::shared_ptr<Texture> load_bump_texture(JobState& job, FilePath const& path, BumpTextureOption options, PixelFormat format, TextureFlag const* flags,
                                           float scale) {
    ScopedSharedResourceKey scoped;
    std::shared_ptr<Texture> result;
    auto const scaled = has_flag(options, BumpTextureOption::scaled);
    if (!scaled) {
        options &= ~(BumpTextureOption::scaled | BumpTextureOption::parallax);
    }
    if (has_flag(options, BumpTextureOption::opaque_alpha)) {
        options &= ~(BumpTextureOption::parallax | BumpTextureOption::inverted_alpha | BumpTextureOption::transparent_alpha);
    } else if (has_flag(options, BumpTextureOption::transparent_alpha)) {
        options &= ~(BumpTextureOption::parallax | BumpTextureOption::inverted_alpha | BumpTextureOption::opaque_alpha);
    }
    auto const effective_scale = scaled ? scale : 0.0f;
    auto const settings = shared_resource_key_data(*flags, effective_scale, static_cast<std::uint8_t>(format), options);
    if (!build_resource_key(job, scoped.key, bump_texture_resource_type(), settings.size(), settings.data(), path)) {
        return result;
    }
    result = get_shared_texture(scoped.key);
    if (result != nullptr) {
        return result;
    }
    auto bitmap = load_bitmap(job, path);
    if (bitmap.get() == nullptr) {
        return result;
    }
    if (scaled) {
        bitmap->convert_height_to_normals(effective_scale, true, true, has_flag(options, BumpTextureOption::parallax), 1);
    }
    apply_bump_format(*bitmap.get(), format, options);
    if (!has_flag(*flags, keeps_bitmap_colors_flags)) {
        auto const width = bitmap->size.width;
        auto const height = bitmap->size.height;
        if (bitmap->reduce_to_single_color()) {
            log_verbose("Optimized(E) %dx%d: %s\n", width, height, path.text.c_str());
        }
    }
    ASSERT(bitmap.get() != nullptr);
    auto const size = bitmap->size;
    auto requested_flags = *flags;
    result = create_bitmap_texture(&size, static_cast<PixelFormat>(format), &requested_flags, PixelFormat::rgba8, bitmap->pixels.get(), size.width);
    if (result != nullptr) {
        register_shared_resource(scoped.key, result);
    }
    return result;
}

std::shared_ptr<Texture> load_colored_texture(JobState& job, std::uint32_t color, FilePath const& path, TextureFlag const* flags,
                                              std::int32_t with_alpha) {
    ScopedSharedResourceKey scoped;
    std::shared_ptr<Texture> result;
    PackedColor tint{color};
    if ((with_alpha & 1) == 0) {
        tint.set_alpha(0xff);
    }
    auto const settings = shared_resource_key_data(tint.channels, *flags, static_cast<std::uint8_t>(with_alpha));
    if (!build_resource_key(job, scoped.key, colored_texture_resource_type(), settings.size(), settings.data(), path)) {
        return result;
    }
    result = get_shared_texture(scoped.key);
    if (result != nullptr) {
        return result;
    }
    auto bitmap = load_bitmap(job, path);
    if (bitmap.get() == nullptr) {
        return result;
    }
    auto const pixel_count = static_cast<std::int64_t>(bitmap->size.width) * bitmap->size.height;
    for (std::int64_t index = 0; index != pixel_count; ++index) {
        PackedColor pixel{bitmap->pixels[index]};
        auto const original = pixel.channels;
        auto const tint_value = tint.channels;
        pixel.set_red(tinted_channel((original & 0xff) << 1, tint_value & 0xff));
        pixel.set_green(tinted_channel((original >> 7) & 0x1fe, (tint_value >> 8) & 0xff));
        pixel.set_blue(tinted_channel((original >> 15) & 0x1fe, (tint_value >> 16) & 0xff));
        pixel.set_alpha(static_cast<std::uint8_t>(tint_value >> 24));
        bitmap->pixels[index] = pixel.channels;
    }
    if (!has_flag(*flags, keeps_bitmap_colors_flags)) {
        auto const width = bitmap->size.width;
        auto const height = bitmap->size.height;
        if (bitmap->reduce_to_single_color()) {
            log_verbose("Optimized(D) %dx%d: %s\n", width, height, path.text.c_str());
        }
    }
    ASSERT(bitmap.get() != nullptr);
    auto const size = bitmap->size;
    auto requested_flags = *flags;
    result = create_bitmap_texture(&size, with_alpha != 0 ? PixelFormat::rgba8 : PixelFormat::rgbx8, &requested_flags, PixelFormat::rgba8,
                                   bitmap->pixels.get(), size.width);
    if (result != nullptr) {
        register_shared_resource(scoped.key, result);
    }
    return result;
}

std::shared_ptr<Texture> load_cube_map_texture(JobState& job, FilePath const& path, PixelFormat texture_type, TextureFlag* flags) {
    ScopedSharedResourceKey scoped;
    std::shared_ptr<Texture> result;
    *flags |= TextureFlag::cube_map;
    auto const settings = shared_resource_key_data(texture_type, *flags);
    if (!build_resource_key(job, scoped.key, cube_map_resource_type(), settings.size(), settings.data(), path)) {
        return result;
    }
    result = get_shared_texture(scoped.key);
    if (result != nullptr) {
        return result;
    }
    auto extension = path.extension();
    to_lower(extension);
    if (extension != ".dds") {
        job.add_load_error(create_unsupported_file_format_error(path, "Unsupported cube map file format"));
        return result;
    }
    auto const file = job.open_file(path, false);
    if (file == nullptr) {
        return result;
    }
    DDSFile loaded;
    auto* const dds = &loaded;
    if (auto const code = dds->load(file.get()); code != 0) {
        job.add_load_error(create_invalid_format_error(path, "Cannot load DDS-File", code));
    } else if (dds->type != DDSTextureType::cube_map) {
        job.add_load_error(create_invalid_format_error(path, "DDS-File is not a cube texture", static_cast<std::int32_t>(dds->type)));
    } else {
        std::array<TextureImageLevels, CUBE_SIDE_COUNT> levels;
        TextureFlag texture_flags = {};
        for (std::int32_t side = 0; side < CUBE_SIDE_COUNT; ++side) {
            auto copied_flags = *flags;
            create_2d_texture_image_from_dds(false, dds, side, texture_type, &copied_flags,
                                             &levels[static_cast<std::size_t>(side)], &texture_flags);
        }
        auto created_flags = texture_flags;
        result = TextureImageLevels::create_cube_texture(levels.data(), &created_flags);
        if (result != nullptr) {
            register_shared_resource(scoped.key, result);
        }
    }
    return result;
}

std::shared_ptr<Texture> load_cube_map_faces_texture(JobState& job, FilePath const* faces, PixelFormat texture_type, TextureFlag* flags) {
    ScopedSharedResourceKey scoped;
    std::shared_ptr<Texture> result;
    *flags |= TextureFlag::cube_map;
    auto const settings = shared_resource_key_data(*flags, texture_type);
    std::array<FilePath const*, CUBE_SIDE_COUNT> const paths = {&faces[0], &faces[1], &faces[2], &faces[3], &faces[4], &faces[5]};
    if (!build_multi_path_resource_key(job, scoped.key, cube_map_faces_resource_type(), settings.size(), settings.data(), paths.data(), CUBE_SIDE_COUNT)) {
        return result;
    }
    result = get_shared_texture(scoped.key);
    if (result != nullptr) {
        return result;
    }
    std::array<IntrusivePointer<Bitmap>, CUBE_SIDE_COUNT> bitmaps;
    for (std::size_t side = 0; side < bitmaps.size(); ++side) {
        bitmaps[side] = load_bitmap(job, faces[side]);
    }
    for (auto const& bitmap : bitmaps) {
        if (bitmap.get() == nullptr) {
            return result;
        }
    }
    if (has_flag(*flags, TextureFlag::resize_cube_faces)) {
        auto const limited = has_flag(*flags, TextureFlag::limit_cube_faces);
        auto largest = 0;
        for (auto const& bitmap : bitmaps) {
            largest = std::max({largest, bitmap->size.width, bitmap->size.height});
        }
        auto size = limited ? std::min(largest, CUBE_MAP_SIZE_LIMIT) : largest;
        if (size != 0) {
            std::uint32_t candidate = 1;
            while (candidate != static_cast<std::uint32_t>(size)) {
                auto const previous = candidate;
                candidate <<= 1;
                if (candidate > static_cast<std::uint32_t>(size)) {
                    size = static_cast<std::int32_t>(previous & 0x7fffffff);
                    break;
                }
            }
        }
        if (size != 0) {
            std::int32_t maximum = 0;
            Renderer::instance()->get_integer(RendererInteger::maximum_cube_map_size, &maximum);
            auto const target = std::min(maximum, size);
            BitmapSize const resized = {.width = target, .height = target};
            for (auto& bitmap : bitmaps) {
                if (bitmap->size.width != target || bitmap->size.height != target) {
                    bitmap->resize(resized, true, true);
                }
            }
        }
    }
    auto const width = bitmaps[0]->size.width;
    auto const height = bitmaps[0]->size.height;
    if (width != height) {
        job.add_path_error_formatted(faces[0], "Cube map bitmap not square.");
    }
    for (std::size_t side = 1; side < bitmaps.size(); ++side) {
        if (bitmaps[side]->size.width != width || bitmaps[side]->size.height != height) {
            job.add_path_error_formatted(faces[side], "All cube map side bitmaps must have identical sizes.");
            return result;
        }
    }
    if (width != height) {
        return result;
    }
    for (auto& bitmap : bitmaps) {
        bitmap->flip_vertical();
    }
    std::array<TextureImageLevels, CUBE_SIDE_COUNT> levels;
    std::array<TextureFlag, CUBE_SIDE_COUNT> texture_flags = {};
    for (std::size_t side = 0; side < levels.size(); ++side) {
        auto* const bitmap = bitmaps[side].get();
        auto const size = bitmap->size;
        auto copied_flags = *flags;
        create_2d_texture_image_from_bitmap(false, &size, PixelFormat::rgba8, reinterpret_cast<std::uint8_t const*>(bitmap->pixels.get()), size.width,
                                            texture_type, &copied_flags, true, &levels[side], &texture_flags[side]);
    }
    auto created_flags = texture_flags[0];
    result = TextureImageLevels::create_cube_texture(levels.data(), &created_flags);
    if (result != nullptr) {
        register_shared_resource(scoped.key, result);
    }
    return result;
}

std::shared_ptr<Texture> load_modulated_texture(JobState& job, FilePath const& path, bool converts_height_to_normals, TextureFlag const* flags,
                                                FilePath const* second_path, bool uses_second_alpha_channel, bool inverts_alpha, float exponent) {
    std::shared_ptr<Texture> result;
    ScopedSharedResourceKey scoped;
    auto const description = shared_resource_key_data(*flags, exponent, converts_height_to_normals, uses_second_alpha_channel, inverts_alpha);
    std::array<FilePath const*, 2> paths = {&path, nullptr};
    std::int32_t path_count = 1;
    if (!second_path->text.empty()) {
        paths[1] = second_path;
        path_count = 2;
    }
    if (!build_multi_path_resource_key(job, scoped.key, modulated_texture_resource_class(), description.size(), description.data(), paths.data(),
                                       path_count)) {
        return result;
    }
    if (auto cached = get_shared_texture(scoped.key); cached != nullptr) {
        return cached;
    }
    auto bitmap = load_bitmap(job, path);
    if (bitmap.get() == nullptr) {
        return result;
    }
    if (converts_height_to_normals) {
        bitmap->convert_height_to_normals(exponent, true, true, false, 1);
    }
    IntrusivePointer<Bitmap> second;
    if (!second_path->text.empty()) {
        second = load_bitmap(job, *second_path);
    }
    if (second.get() == nullptr) {
        bitmap->set_alpha(inverts_alpha ? 0 : 0xff);
    } else {
        auto const width = bitmap->size.width;
        auto const height = bitmap->size.height;
        if (second->size.width != width || second->size.height != height) {
            second->resize({.width = width, .height = height}, false, true);
        }
        if (height >= 1 && width >= 1) {
            auto const inversion = inverts_alpha ? 0xffffffffu : 0u;
            for (std::int64_t row = 0; row != bitmap->size.height; ++row) {
                for (std::int64_t column = 0; column != bitmap->size.width; ++column) {
                    auto const source_pixel = second->pixels[row * second->size.width + column];
                    auto& target_pixel = bitmap->pixels[row * bitmap->size.width + column];
                    PackedColor color{.channels = target_pixel};
                    if (uses_second_alpha_channel) {
                        color.set_alpha(static_cast<std::uint8_t>((source_pixel >> 24) ^ inversion));
                    } else {
                        auto const sum = ((source_pixel >> 8) & 0xffu) + (source_pixel & 0xffu) + ((source_pixel >> 16) & 0xffu);
                        auto const average = (sum + 1) / 3;
                        color.set_alpha(static_cast<std::uint8_t>(inverts_alpha ? 0xff - average : average));
                    }
                    target_pixel = color.channels;
                }
            }
        }
    }
    if (!has_flag(*flags, keeps_bitmap_colors_flags)) {
        auto const width = bitmap->size.width;
        auto const height = bitmap->size.height;
        if (bitmap->reduce_to_single_color()) {
            log_verbose("Optimized(F) %dx%d: %s\n", width, height, path.text.c_str());
        }
    }
    result = create_texture_from_bitmap(bitmap.get(), PixelFormat::rgba8, flags);
    if (result != nullptr) {
        register_shared_resource(scoped.key, result);
    }
    return result;
}

std::shared_ptr<Texture> load_combined_texture(JobState& job, std::int32_t source_count, CombinedTextureSource const* sources, PixelFormat type,
                                               TextureFlag const* flags, TextureLoadOptions const* options) {
    std::shared_ptr<Texture> result;
    if (source_count > COMBINED_SOURCE_LIMIT) {
        return result;
    }
    ScopedSharedResourceKey scoped;
    auto const settings = shared_resource_key_data(*flags, type, *options);
    std::array<FilePath const*, COMBINED_SOURCE_LIMIT> paths;
    std::int32_t path_count = 0;
    for (std::int32_t index = 0; index < source_count; ++index) {
        if (!sources[index].path.text.empty()) {
            paths[static_cast<std::size_t>(path_count++)] = &sources[index].path;
        }
    }
    if (!build_multi_path_resource_key(job, scoped.key, combined_texture_resource_class(), settings.size(), settings.data(), paths.data(), path_count)) {
        return result;
    }
    for (std::int32_t index = 0; index < source_count; ++index) {
        scoped.key.append(sources[index].expression.size(), sources[index].expression.data(), true);
    }
    result = get_shared_texture(scoped.key);
    if (result != nullptr) {
        return result;
    }
    std::array<IntrusivePointer<Bitmap>, COMBINED_SOURCE_LIMIT> bitmaps;
    std::array<Bitmap*, COMBINED_SOURCE_LIMIT> resized{};
    BitmapSize reference_size;
    auto reference_index = REFERENCE_INDEX_NONE;
    for (std::int32_t index = 0; index < source_count; ++index) {
        auto const& source = sources[index];
        bitmaps[static_cast<std::size_t>(index)] = load_bitmap(job, source.path);
        auto* const bitmap = bitmaps[static_cast<std::size_t>(index)].get();
        if (bitmap == nullptr) {
            continue;
        }
        if (!source.expression.empty()) {
            source.apply_pixel_expression(job, *bitmap);
        }
        resized[static_cast<std::size_t>(index)] = bitmap;
        if (reference_index == REFERENCE_INDEX_NONE) {
            reference_size = bitmap->size;
            reference_index = index;
            continue;
        }
        if (reference_size.width == bitmap->size.width && reference_size.height == bitmap->size.height) {
            continue;
        }
        bitmap->resize(reference_size, false, true);
    }
    if (reference_index == REFERENCE_INDEX_NONE) {
        return result;
    }
    std::array<std::uint8_t, 8> ranges = {0, 0, 0, 0, 0xff, 0xff, 0xff, 0xff};
    options->measure_channel_ranges(ranges, source_count, resized.data());
    auto* const reference = bitmaps[static_cast<std::size_t>(reference_index)].get();
    auto const pixel_count = static_cast<std::int64_t>(reference_size.width) * reference_size.height;
    if (static_cast<std::int32_t>(pixel_count) != 0) {
        std::array<std::uint32_t, COMBINED_SOURCE_LIMIT> words{};
        for (std::int64_t pixel = 0; pixel != pixel_count; ++pixel) {
            words[0] = 0xffffffff;
            for (std::int32_t index = 0; index < source_count; ++index) {
                auto* const bitmap = bitmaps[static_cast<std::size_t>(index)].get();
                if (bitmap != nullptr) {
                    words[static_cast<std::size_t>(index)] = bitmap->pixels[pixel];
                }
            }
            reference->pixels[pixel] = options->mix_channels(ranges, source_count, words.data());
        }
    }
    if (!has_flag(*flags, keeps_bitmap_colors_flags)) {
        auto const width = reference->size.width;
        auto const height = reference->size.height;
        if (reference->reduce_to_single_color()) {
            log_verbose("Optimized(C) %dx%d: %s\n", width, height, sources[reference_index].path.text.c_str());
        }
    } else {
        ASSERT(reference != nullptr);
    }
    auto const size = reference->size;
    auto requested_flags = *flags;
    result = create_bitmap_texture(&size, type, &requested_flags, PixelFormat::rgba8, reference->pixels.get(), size.width);
    if (result != nullptr) {
        register_shared_resource(scoped.key, result);
    }
    return result;
}
}

