#include "nolimits/message_entry.hpp"

#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_render_view.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace nolimits {

namespace {

constexpr engine::TextureFlag image_texture_flags =
    engine::TextureFlag::srgb | engine::TextureFlag::srgb_scaling | engine::clamped_texture_flags | engine::TextureFlag::mipmaps;

template <typename Owners>
void set_owners_visible(Owners& owners, bool visible) {
    if (owners[0].batch == nullptr) {
        return;
    }
    owners[0].unregister();
    for (auto index = MESSAGE_OUTLINE_COUNT; index >= 1; --index) {
        owners[index].unregister();
    }
    if (!visible) {
        return;
    }
    for (std::size_t index = 1; index <= MESSAGE_OUTLINE_COUNT; ++index) {
        owners[index].register_batch();
    }
    owners[0].register_batch();
}

}

void MessageEntry::fill_from_text(MessageColors const* colors, std::string const* message,
                                  std::shared_ptr<engine::gui::TextureGlyphFont> const* font) {
    state = MessageEntryState::glyph;
    text = *message;
    if (image_owners[0].batch == nullptr) {
        image_owners[0].create_batch();
        image_owners[0].set_color(colors->text);
        image_owners[0].set_front_layer(false);
        for (std::size_t index = 1; index <= MESSAGE_OUTLINE_COUNT; ++index) {
            image_owners[index].create_batch();
            image_owners[index].set_color(colors->outline);
            image_owners[index].set_front_layer(true);
        }
    }
    image_owners[0].set_text(message, font);
    for (std::size_t index = 1; index <= MESSAGE_OUTLINE_COUNT; ++index) {
        image_owners[index].assign_from(&image_owners[0]);
    }
}

void MessageEntry::fill_from_image(MessageColors const* colors, engine::JobState* job, std::string const* path, std::int32_t width,
                                   std::int32_t height) {
    state = MessageEntryState::image;
    text = *path;
    if (text_owners[0].batch != nullptr) {
        text_owners[0].release();
    }
    for (std::size_t index = 1; index <= MESSAGE_OUTLINE_COUNT; ++index) {
        text_owners[index].release();
    }
    engine::FilePath file(*path);
    auto flags = image_texture_flags;
    auto const texture = engine::load_texture(*job, file, engine::PixelFormat::rgba8, &flags, nullptr);
    if (texture != nullptr) {
        text_owners[0].create(&texture);
    }
    if (text_owners[0].batch != nullptr) {
        engine::Vector2<float> const range = {.x = static_cast<float>(width), .y = static_cast<float>(height)};
        text_owners[0].set_color(colors->text);
        text_owners[0].set_first_range(&range);
        text_owners[0].set_front_layer(false);
        for (std::size_t index = 1; index <= MESSAGE_OUTLINE_COUNT; ++index) {
            text_owners[index].create(&texture);
            text_owners[index].set_color(colors->outline);
            text_owners[index].set_first_range(&range);
            text_owners[index].set_front_layer(true);
        }
    }
    for (auto& owner : image_owners) {
        owner.reset();
    }
}

void MessageEntry::set_visible(bool visible) {
    if (state == MessageEntryState::image) {
        set_owners_visible(text_owners, visible);
        return;
    }
    if (state == MessageEntryState::glyph) {
        set_owners_visible(image_owners, visible);
    }
}

void MessageEntry::place(engine::gui::Point const* position, engine::Vector2<float> const* offsets) {
    auto const x = static_cast<float>(position->x);
    auto const y = static_cast<float>(position->y);
    if (state == MessageEntryState::image) {
        if (text_owners[0].batch == nullptr) {
            return;
        }
        engine::Vector2<float> const main_range = {.x = x, .y = y};
        text_owners[0].set_second_range(&main_range);
        for (std::size_t index = 1; index <= MESSAGE_OUTLINE_COUNT; ++index) {
            engine::Vector2<float> const range = {.x = offsets[index - 1].x + x, .y = offsets[index - 1].y + y};
            text_owners[index].set_second_range(&range);
        }
        return;
    }
    if (state == MessageEntryState::glyph) {
        if (image_owners[0].batch == nullptr) {
            return;
        }
        image_owners[0].set_offset(x, y);
        for (std::size_t index = 1; index <= MESSAGE_OUTLINE_COUNT; ++index) {
            image_owners[index].set_offset(offsets[index - 1].x + x, offsets[index - 1].y + y);
        }
    }
}

engine::Vector2<float> MessageEntry::entry_size() const {
    if (state == MessageEntryState::image) {
        return text_owners[0].first_range_size();
    }
    return image_owners[0].extent();
}

bool MessageEntry::has_batch() const {
    if (state == MessageEntryState::image) {
        return text_owners[0].batch != nullptr;
    }
    if (state == MessageEntryState::glyph) {
        return image_owners[0].batch != nullptr;
    }
    return false;
}
}
