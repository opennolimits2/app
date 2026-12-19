#pragma once

#include "engine/gui/gui_image_batch_owner.hpp"
#include "engine/gui/gui_text_batch_owner.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/vector.hpp"
#include "nolimits/message_colors.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace engine {
struct JobState;
}

namespace nolimits {
enum class MessageEntryState {
    empty,
    glyph,
    image,
};

constexpr std::size_t MESSAGE_OWNER_COUNT = 13;
constexpr std::size_t MESSAGE_OUTLINE_COUNT = 12;

struct MessageEntry {
    std::string text;
    std::array<engine::gui::GuiImageBatchOwner, MESSAGE_OWNER_COUNT> image_owners;
    std::array<engine::gui::GuiTextBatchOwner, MESSAGE_OWNER_COUNT> text_owners;
    MessageEntryState state = MessageEntryState::empty;

    MessageEntry() = default;
    MessageEntry(MessageEntry const&) = delete;
    MessageEntry& operator=(MessageEntry const&) = delete;
    void fill_from_text(MessageColors const* colors, std::string const* message, std::shared_ptr<engine::gui::TextureGlyphFont> const* font);
    void fill_from_image(MessageColors const* colors, engine::JobState* job, std::string const* path, std::int32_t width, std::int32_t height);
    void set_visible(bool visible);
    void place(engine::gui::Point const* position, engine::Vector2<float> const* offsets);
    engine::Vector2<float> entry_size() const;
    bool has_batch() const;
};
}
