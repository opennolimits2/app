#include "engine/gui/image_view.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/image_bitmap.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/material_shader.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

namespace engine::gui {
IntrusivePointer<View> ImageView::clone() {
    std::uint32_t const created_flags = 0;
    auto created = create_image_view(created_flags);
    auto* image_view = created.release_ownership();
    IntrusivePointer<View> result{image_view};
    copy_properties(image_view);
    auto const source_flags = image_flags;
    image_view->set_low_quality_scale((source_flags & image_flag_bit(ImageFlag::low_quality_scale)) != 0);
    image_view->set_keep_proportions((source_flags & image_flag_bit(ImageFlag::keep_proportions)) != 0);
    image_view->set_alpha_blending((source_flags & image_flag_bit(ImageFlag::alpha_blending_disabled)) == 0);
    image_view->set_opaque((source_flags & image_flag_bit(ImageFlag::opaque)) != 0);
    image_view->set_repeat_mode((source_flags & image_flag_bit(ImageFlag::repeat_mode)) != 0);
    constexpr auto COPIED_WITHOUT_REFRESH = image_flag_bit(ImageFlag::hand_cursor) | image_flag_bit(ImageFlag::mouse_events_disabled);
    image_view->image_flags = (image_view->image_flags & ~COPIED_WITHOUT_REFRESH) | (source_flags & COPIED_WITHOUT_REFRESH);
    return result;
}

ImageView::ImageView(std::uint32_t flags) {
    image_flags = flags;
    apply_current_skin();
}

bool ImageView::load_path_image(JobState& job, FilePath const& path) {
    image.reset();
    if (!path.text.empty()) {
        image = ImageBitmap::load(job, path, *this);
    }
    invalidate_area(nullptr);
    return image != nullptr;
}

IntrusivePointer<Bitmap> ImageView::load_bitmap(JobState& job, FilePath const& path) const {
    if (path.text.empty()) {
        return {};
    }
    auto const fix_alpha = (image_flags & image_flag_bit(ImageFlag::fix_alpha)) != 0;
    auto loaded = bitmap_loader != nullptr ? bitmap_reference(bitmap_loader->cached_bitmap(&job, &path, fix_alpha)) : load_gui_bitmap(job, path, fix_alpha);
    if ((image_flags & image_flag_bit(ImageFlag::inverted)) == 0 || loaded == nullptr) {
        return loaded;
    }
    auto const linear = inversion_gamma == -1.0f;
    loaded->apply_tone_curve(linear ? 1.0f : inversion_gamma, linear ? ToneCurve::linear_inverted : ToneCurve::gamma, -1.0f, 1.0f);
    return loaded;
}

ImageView::~ImageView() = default;

namespace {
constexpr auto NEGATIVE_ROUNDING_BIAS = -0.49999988f;

constexpr auto POSITIVE_ROUNDING_BIAS = 0.5f;
}

Size ImageView::fitted_size(BitmapSize const& source, std::int32_t width, std::int32_t height, bool keeps_proportions) {
    if (!keeps_proportions) {
        return {.width = width, .height = height};
    }
    auto const ratio = static_cast<float>(source.width) / static_cast<float>(source.height);
    auto const proportional_width = ratio * static_cast<float>(height);
    auto const width_bias = !(proportional_width >= 0.0f) ? NEGATIVE_ROUNDING_BIAS : POSITIVE_ROUNDING_BIAS;
    auto fitted_width = static_cast<std::int32_t>(proportional_width + width_bias);
    if (fitted_width > width) {
        auto const proportional_height = static_cast<float>(width) / ratio;
        auto const height_bias = !(proportional_height >= 0.0f) ? NEGATIVE_ROUNDING_BIAS : POSITIVE_ROUNDING_BIAS;
        height = static_cast<std::int32_t>(proportional_height + height_bias);
        fitted_width = width;
    }
    return {.width = fitted_width != 0 ? fitted_width : 1, .height = height != 0 ? height : 1};
}

void ImageView::release_scaled_bitmap() {
    if (image == nullptr) {
        return;
    }
    auto* scaled = image->scaled_bitmap.get();
    if (scaled == nullptr) {
        return;
    }
    image->scaled_bitmap.reset();
}

FilePath& ImageView::image_path() {
    return image_path_value;
}

char const* ImageView::skin_class_name() const {
    return "imageView";
}

ImageView* ImageView::as_image_view() {
    return this;
}

void ImageView::set_keep_proportions(bool keep_proportions) {
    auto const flags = image_flags;
    auto const bit = image_flag_bit(ImageFlag::keep_proportions);
    if ((flags & bit) == static_cast<std::uint32_t>(keep_proportions)) {
        return;
    }
    image_flags = (flags & ~bit) | static_cast<std::uint32_t>(keep_proportions);
    release_scaled_bitmap();
    invalidate_area(nullptr);
}

void ImageView::set_low_quality_scale(bool low_quality_scale) {
    auto const flags = image_flags;
    auto const bit = image_flag_bit(ImageFlag::low_quality_scale);
    if (static_cast<std::uint32_t>(low_quality_scale) == (flags & bit) >> 1) {
        return;
    }
    image_flags = (flags & ~bit) | (low_quality_scale ? bit : 0u);
    if (low_quality_scale) {
        release_scaled_bitmap();
    }
    invalidate_area(nullptr);
}

void ImageView::set_repeat_mode(bool repeat_mode) {
    auto const flags = image_flags;
    auto const bit = image_flag_bit(ImageFlag::repeat_mode);
    if (static_cast<std::uint32_t>(repeat_mode) == (flags & bit) >> 4) {
        return;
    }
    image_flags = (flags & ~bit) | (repeat_mode ? bit : 0u);
    if (repeat_mode) {
        release_scaled_bitmap();
    }
    invalidate_area(nullptr);
}

void ImageView::set_hand_cursor(bool hand_cursor) {
    auto const bit = image_flag_bit(ImageFlag::hand_cursor);
    image_flags = (image_flags & ~bit) | (hand_cursor ? bit : 0u);
}

void ImageView::set_mouse_events(bool mouse_events) {
    auto const bit = image_flag_bit(ImageFlag::mouse_events_disabled);
    image_flags = (image_flags & ~bit) | (mouse_events ? 0u : bit);
}

void ImageView::set_alpha_blending(bool alpha_blending) {
    auto const flags = image_flags;
    auto const bit = image_flag_bit(ImageFlag::alpha_blending_disabled);
    if (((flags & bit) == 0) == alpha_blending) {
        return;
    }
    image_flags = (flags & ~bit) | (alpha_blending ? 0u : bit);
    invalidate_area(nullptr);
}

void ImageView::set_opaque(bool opaque) {
    auto const flags = image_flags;
    auto const bit = image_flag_bit(ImageFlag::opaque);
    if (static_cast<std::uint32_t>(opaque) == (flags & bit) >> 6) {
        return;
    }
    image_flags = (flags & ~bit) | (opaque ? bit : 0u);
    invalidate_area(nullptr);
}

void ImageView::set_fix_alpha(bool fix_alpha) {
    auto const flags = image_flags;
    auto const bit = image_flag_bit(ImageFlag::fix_alpha);
    if (static_cast<std::uint32_t>(fix_alpha) == (flags & bit) >> 7) {
        return;
    }
    image_flags = (flags & ~bit) | (fix_alpha ? bit : 0u);
    invalidate_area(nullptr);
}

void ImageView::set_image(ImageBitmap* replacement) {
    image_path().clear();
    if (image.get() == replacement) {
        return;
    }
    image = IntrusivePointer<ImageBitmap>::retained(replacement);
    invalidate_area(nullptr);
}

void ImageView::set_bitmap_loader(BitmapLoader* replacement) {
    if (bitmap_loader.get() == replacement) {
        return;
    }
    bitmap_loader = IntrusivePointer<BitmapLoader>::retained(replacement);
}

void ImageView::size_changed(Size const* size) {
    View::size_changed(size);
    invalidate_area(nullptr);
}

bool ImageView::mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const*) {
    if ((image_flags & image_flag_bit(ImageFlag::mouse_events_disabled)) != 0) {
        return false;
    }
    if (!down) {
        fire_mouse_up(button, point);
        return false;
    }
    fire_mouse_down(button, point);
    if (button != MouseButton::left) {
        return false;
    }
    press(true);
    return true;
}

void ImageView::paint(Graphics* graphics) {
    draw_skin(graphics, nullptr);
    auto const width = rect.width;
    auto const height = rect.height;
    if (width < 1 || height < 1) {
        return;
    }
    auto& path = image_path();
    if (!path.text.empty()) {
        JobState job;
        load_path_image(job, path);
        path.clear();
    }
    if (image == nullptr) {
        return;
    }
    auto* const source = image->bitmap.get();
    if (source == nullptr) {
        return;
    }
    auto const source_width = source->size.width;
    auto const source_height = source->size.height;
    if (source_width < 1 || source_height < 1) {
        return;
    }
    auto const flags = image_flags;
    auto const translucent_mode = (flags & image_flag_bit(ImageFlag::alpha_blending_disabled)) != 0 ? BlendMode::copy_keeping_alpha : BlendMode::alpha_blend;
    auto const previous_mode = graphics->set_blend_mode((flags & image_flag_bit(ImageFlag::opaque)) != 0 ? BlendMode::copy : translucent_mode);
    if (source_width == width && source_height == height) {
        graphics->draw_bitmap_region(0, 0, source, 0, 0, source_width, source_height);
    } else if ((flags & image_flag_bit(ImageFlag::repeat_mode)) != 0) {
        for (std::int32_t y = 0; y < height; y += source_height) {
            for (std::int32_t x = 0; x < width; x += source_width) {
                graphics->draw_bitmap_region(x, y, source, 0, 0, source_width, source_height);
            }
        }
    } else if ((flags & image_flag_bit(ImageFlag::low_quality_scale)) != 0) {
        graphics->draw_bitmap_scaled(0, 0, width, height, false, false, source, 0, 0, source_width, source_height);
    } else {
        auto const keeps_proportions = (flags & image_flag_bit(ImageFlag::keep_proportions)) != 0;
        auto const* const scaled = image->scaled(fitted_size(source->size, width, height, keeps_proportions), bitmap_loader.get());
        graphics->draw_bitmap_region((width - scaled->size.width) / 2, (height - scaled->size.height) / 2, scaled, 0, 0, scaled->size.width,
                                     scaled->size.height);
    }
    graphics->set_blend_mode(previous_mode);
}

void ImageView::string_value_changed() {
    FilePath path(string_value());
    if (path.is_local_path(true)) {
        image_path().assign_moved(path);
        invalidate_area(nullptr);
    }
    View::string_value_changed();
}
}
