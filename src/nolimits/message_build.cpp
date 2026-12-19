#include "engine/gui/gui.hpp"
#include "engine/job_state.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_render_view.hpp"
#include "nolimits/message_entry.hpp"
#include "nolimits/queued_message_list.hpp"
#include "nolimits/user_interface.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr float DEFAULT_LEFT_MARGIN_FACTOR = 0.1f;

std::unique_ptr<MessageEntry> take_completed_entry(std::vector<std::unique_ptr<MessageEntry>>& completed, MessageEntryState state) {
    for (auto index = completed.size(); index > 0; --index) {
        if (completed[index - 1]->state != state) {
            continue;
        }
        auto entry = std::move(completed[index - 1]);
        completed.erase(completed.begin() + static_cast<std::ptrdiff_t>(index - 1));
        return entry;
    }
    return nullptr;
}

std::unique_ptr<MessageEntry> acquire_entry(MessageQueue* messages, MessageEntryState state) {
    if (auto entry = take_completed_entry(messages->completed_messages, state)) {
        return entry;
    }
    return std::make_unique<MessageEntry>();
}

MessageEntry* append_entry(QueuedMessageList* list, MessageQueue* messages, MessageEntryState state) {
    auto& slot = list->messages.emplace_back();
    slot = acquire_entry(messages, state);
    return slot.get();
}

engine::gui::Size measure_message_list(QueuedMessageList const* list) {
    engine::gui::Size measured;
    for (auto const& slot : list->messages) {
        auto* const entry = slot.get();
        std::int32_t width = 0;
        std::int32_t height = 0;
        if (entry->has_batch()) {
            auto const size = entry->entry_size();
            width = static_cast<std::int32_t>(std::ceil(size.x));
            height = static_cast<std::int32_t>(std::ceil(size.y));
        }
        measured.width += width;
        measured.height = std::max(measured.height, height);
    }
    return measured;
}
}

void build_message(QueuedMessageList* list, MessageQueue* messages, std::string* text, std::shared_ptr<engine::gui::TextureGlyphFont>* shared) {
    if (text->empty()) {
        return;
    }
    auto* const entry = append_entry(list, messages, MessageEntryState::glyph);
    entry->fill_from_text(&messages->colors, text, shared);
    entry->set_visible(true);
}

void QueuedMessageList::build_image_message(MessageQueue* messages, engine::JobState* job, std::string* path, std::int32_t width, std::int32_t height) {
    if (path->empty()) {
        return;
    }
    auto* const entry = append_entry(this, messages, MessageEntryState::image);
    entry->fill_from_image(&messages->colors, job, path, width, height);
    entry->set_visible(true);
}

void drain_queued_messages(QueuedMessageList* list, std::vector<std::unique_ptr<MessageEntry>>* completed_messages) {
    for (auto& slot : list->messages) {
        slot->set_visible(false);
        completed_messages->push_back(std::move(slot));
    }
    list->messages.clear();
}

void place_message_list(QueuedMessageList* list, engine::gui::Point const* origin, engine::Vector2<float> const* offsets) {
    if (list->messages.empty()) {
        return;
    }
    std::int32_t tallest = 0;
    for (auto const& slot : list->messages) {
        auto* const entry = slot.get();
        auto height = 0;
        if (entry->has_batch()) {
            height = static_cast<std::int32_t>(std::ceil(entry->entry_size().y));
        }
        tallest = std::max(tallest, height);
    }
    auto position = engine::gui::Point{.x = origin->x, .y = 0};
    for (auto const& slot : list->messages) {
        auto* const entry = slot.get();
        std::int32_t width = 0;
        std::int32_t height = 0;
        if (entry->has_batch()) {
            auto const size = entry->entry_size();
            width = static_cast<std::int32_t>(std::ceil(size.x));
            height = static_cast<std::int32_t>(std::ceil(size.y));
        }
        auto const difference = tallest - height;
        position.y = origin->y + difference / 2;
        entry->place(&position, offsets);
        position.x += width;
    }
}

void update_first_message_list(MessageQueue* messages) {
    auto* const list = messages->first_message_list.get();
    if (list == nullptr || list->messages.empty()) {
        return;
    }
    auto const measured = measure_message_list(list);
    auto const total_width = measured.width;
    auto const tallest = measured.height;
    auto const screen = *engine::gui::screen_size();
    engine::gui::Point origin;
    if (list->centered) {
        auto const horizontal = screen.width - total_width;
        origin.x = horizontal / 2;
        auto const vertical = screen.height - tallest;
        origin.y = vertical / 2;
    } else {
        auto const tall = static_cast<float>(tallest);
        origin.x = engine::round_to_integer(tall * DEFAULT_LEFT_MARGIN_FACTOR);
        origin.y = screen.height - tallest - engine::round_to_integer(tall * 0.15f);
    }
    place_message_list(list, &origin, messages->outline_offsets.data());
}

void MessageQueue::update_second_message_list() {
    auto* const list = second_message_list.get();
    if (list == nullptr) {
        return;
    }
    auto const measured = measure_message_list(list);
    auto const screen = *engine::gui::screen_size();
    engine::gui::Point origin;
    origin.x = static_cast<std::int32_t>(static_cast<float>(screen.width - measured.width) * 0.5f);
    origin.y = static_cast<std::int32_t>(std::ceil(static_cast<float>(measured.height) * DEFAULT_LEFT_MARGIN_FACTOR));
    if (head_mounted_mode()) {
        origin.y = static_cast<std::int32_t>(static_cast<double>(screen.height) * 0.3 + static_cast<double>(origin.y));
    }
    place_message_list(list, &origin, outline_offsets.data());
}
}
