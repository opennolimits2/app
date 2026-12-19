#include "nolimits/main.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/pixel_format.hpp"
#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"
#include "engine/texture_load_options.hpp"
#include "nolimits/loading_preview_custom_texture_set.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/park_preview_loader.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::int32_t BLURRED_SIZE_LIMIT = 0x200;
constexpr std::int32_t BLUR_KERNEL_SIZE = 0x3b;
constexpr engine::TextureFlag blurred_texture_flags =
    engine::TextureFlag::srgb | engine::TextureFlag::no_resize | engine::TextureFlag::no_compress | engine::clamped_texture_flags;
constexpr engine::TextureFlag gradient_texture_flags =
    engine::TextureFlag::no_resize | engine::TextureFlag::no_compress | engine::clamped_texture_flags | engine::TextureFlag::mipmaps;
constexpr std::int32_t GRADIENT_WIDTH = 32;

}

void LoadingPreviewCustomTextureSet::assign_blurred_texture(engine::Bitmap* source) {
    auto blurred = engine::create_bitmap();
    auto const size = engine::BitmapSize{.width = std::min(source->size.width, BLURRED_SIZE_LIMIT), .height = std::min(source->size.height, BLURRED_SIZE_LIMIT)};
    blurred->set_size(size);
    source->scale_into(size, true, true, blurred->pixels.get());
    std::array<float, 64> kernel;
    engine::Bitmap::gaussian_kernel(BLUR_KERNEL_SIZE, kernel.data());
    blurred->blur(BLUR_KERNEL_SIZE, kernel.data(), 1);
    blurred->set_alpha(0xff);
    auto flags = with_flag(blurred_texture_flags, engine::TextureFlag::mipmaps, blurred->size.is_power_of_two());
    auto texture = engine::create_texture_from_bitmap(blurred.get(), engine::PixelFormat::rgba8, &flags);
    if (texture == nullptr) {
        return;
    }
    first_texture = texture;
    plane_infos[0].aspect_ratio = 1.0f;
    plane_infos[0].draw_mode = engine::gui::DrawMode::opaque;
    plane_infos[0].layout = engine::gui::CustomTextureLayout::stretched;
}

void Main::build_loading_images(engine::Bitmap* bitmap, bool park_image) {
    if (loading_preview_textures != nullptr) {
        loading_preview_textures.reset();
        loading_image_missing = false;
        loading_image_fills_screen = false;
    }
    auto* const head_mounted_display = engine::head_mounted_display();
    auto* const created = new LoadingPreviewCustomTextureSet();
    loading_preview_textures.reset(created);
    auto* const renderer = engine::Renderer::instance();
    std::int32_t maximum_size = 1;
    renderer->get_integer(engine::RendererInteger::maximum_texture_size, &maximum_size);
    if (bitmap->size.width > maximum_size || bitmap->size.height > maximum_size) {
        auto const aspect = static_cast<float>(bitmap->size.width) / static_cast<float>(bitmap->size.height);
        auto const limit = static_cast<float>(maximum_size);
        engine::BitmapSize limited_size;
        if (bitmap->size.width > bitmap->size.height) {
            auto const scaled = engine::round_to_integer(limit / aspect);
            auto const limited = scaled < maximum_size ? scaled : maximum_size;
            limited_size = {.width = maximum_size, .height = scaled > 1 ? limited : 1};
        } else {
            auto const scaled = engine::round_to_integer(aspect * limit);
            auto const limited = scaled < maximum_size ? scaled : maximum_size;
            limited_size = {.width = scaled > 1 ? limited : 1, .height = maximum_size};
        }
        bitmap->resize(limited_size, true, true);
    }
    auto const fullscreen_mode = engine::window_fullscreen_mode();
    auto const render_to_texture = fullscreen_mode == engine::FullscreenMode::native || fullscreen_mode == engine::FullscreenMode::exclusive
                                       ? true
                                       : renderer->get_boolean(engine::RendererBoolean::fullscreen);
    auto layout = engine::gui::CustomTextureLayout::fit;
    bool blurred_backdrop = false;
    if (head_mounted_display == nullptr) {
        blurred_backdrop = park_image;
        layout = engine::gui::CustomTextureLayout::cropped;
        if (park_image && render_to_texture) {
            layout = engine::gui::CustomTextureLayout::fit;
            blurred_backdrop = false;
            loading_image_fills_screen = true;
        }
    }
    bitmap->set_alpha(0xff);
    auto& images = *created;
    bool has_preview = false;
    if (blurred_backdrop) {
        images.assign_blurred_texture(bitmap);
        has_preview = images.first_texture != nullptr;
    }
    auto flags = with_flag(blurred_texture_flags, engine::TextureFlag::mipmaps, bitmap->size.is_power_of_two());
    auto full = engine::create_texture_from_bitmap(bitmap, engine::PixelFormat::rgba8, &flags);
    if (full != nullptr) {
        auto& slot = images.plane_infos[has_preview ? 1 : 0];
        slot.aspect_ratio = 1.0f;
        slot.draw_mode = engine::gui::DrawMode::opaque;
        if (blurred_backdrop) {
            if (images.first_texture == nullptr) {
                layout = engine::gui::CustomTextureLayout::cropped;
            } else {
                auto gradient = engine::create_bitmap();
                gradient->set_size({.width = GRADIENT_WIDTH, .height = 1});
                for (std::int32_t index = 0; index < GRADIENT_WIDTH; ++index) {
                    auto const fraction = static_cast<float>(index) / 31.0f;
                    auto const widened = static_cast<double>(fraction);
                    auto const curve = static_cast<float>(widened * widened * 0.2 + 0.5);
                    auto const level = engine::round_to_integer(curve * 255.0f);
                    auto const limited = level < 0xff ? level : 0xff;
                    gradient->pixels[index] = static_cast<std::uint32_t>(limited > 0 ? limited : 0) << 24;
                }
                auto gradient_flags = gradient_texture_flags;
                images.gradient_texture = engine::create_texture_from_bitmap(gradient.get(), engine::PixelFormat::rgba8, &gradient_flags);
                layout = engine::gui::CustomTextureLayout::fit_with_overlay;
            }
        }
        slot.layout = layout;
        images.second_texture = full;
    }
    loading_image_missing = !park_image;
}

}
