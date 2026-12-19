#include "engine/gui/gui_menu_item_icons.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>

namespace engine::gui {
Bitmap* MenuItemIcons::icon(bool is_enabled) {
    return icon(is_enabled, size);
}

Bitmap* MenuItemIcons::icon(bool is_enabled, BitmapSize const& icon_size) {
    if (source == nullptr || icon_size.width < 1 || icon_size.height < 1) {
        return nullptr;
    }
    auto const dark = is_dark_skin();
    auto& cached = scaled[(is_enabled ? 1u : 0u) | (dark ? 2u : 0u)];
    if (cached != nullptr && cached->size.width == icon_size.width && cached->size.height == icon_size.height) {
        return cached.get();
    }
    auto created = create_bitmap();
    created->set_size(icon_size);
    source->scale_into(icon_size, true, true, created->pixels.get());
    if (dark && adjusts_for_dark_skin) {
        created->apply_tone_curve(dark_gamma, ToneCurve::gamma, dark_scale, dark_offset);
    }
    if (!is_enabled) {
        auto const count = static_cast<std::int64_t>(created->size.width) * created->size.height;
        for (std::int64_t index = 0; index < count; ++index) {
            auto const pixel = created->pixels[index];
            auto const channel_sum = ((pixel >> 8) & 0xff) + (pixel & 0xff) + ((pixel >> 16) & 0xff);
            auto const gray = channel_sum / 6 + 0x78;
            auto const scaled_alpha = static_cast<float>(pixel >> 24) * 0.4f;
            auto const alpha = static_cast<std::uint32_t>(static_cast<std::int32_t>(scaled_alpha + 0.5f));
            created->pixels[index] = (gray << 16) | (alpha << 24) | (gray << 8) | gray;
        }
    }
    cached = std::move(created);
    return cached.get();
}

void MenuItemIcons::set_from_bitmap(engine::Bitmap* bitmap, std::int32_t width, std::int32_t height) {
    source = IntrusivePointer<Bitmap>::retained(bitmap);
    size = {.width = width, .height = height};
    for (auto& cached : scaled) {
        cached.reset();
    }
}

void MenuItemIcons::set_dark_skin_adjustment(float gamma, float scale, float offset, bool adjusts) {
    if (adjusts_for_dark_skin == adjusts && dark_gamma == gamma && dark_scale == scale && dark_offset == offset) {
        return;
    }
    adjusts_for_dark_skin = adjusts;
    dark_gamma = gamma;
    dark_scale = scale;
    dark_offset = offset;
    scaled[2].reset();
    scaled[3].reset();
}

float MenuItemIcons::aspect_ratio() const {
    if (source == nullptr || source->size.height < 1) {
        return 1.0f;
    }
    return static_cast<float>(source->size.width) / static_cast<float>(source->size.height);
}
}
