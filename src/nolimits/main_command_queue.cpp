#include "nolimits/user_interface.hpp"

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/texture_glyph_font.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"
#include "nolimits/editor_window_helpers.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_render_view.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/play.hpp"
#include "nolimits/queued_message_list.hpp"

#include <algorithm>
#include <array>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace nolimits {
void MainCommandQueue::synchronize() {
    auto* const queue_messages = messages.get();
    if (auto const* list = queue_messages->second_message_list.get(); list != nullptr && !list->messages.empty()) {
        queue_messages->update_second_message_list();
    }
    auto const* list = queue_messages->first_message_list.get();
    if (list == nullptr || list->messages.empty()) {
        return;
    }
    update_first_message_list(queue_messages);
}

std::uint32_t MainCommandQueue::post_message(char const* text) {
    auto* const messages = this->messages.get();
    auto const* const options = &this->options[static_cast<std::size_t>(options_depth)];
    messages->pending_text.assign(text);
    return messages->enqueue(options, &messages->pending_text);
}

std::uint32_t MainCommandQueue::post_message_format(char const* format, ...) {
    std::va_list arguments;
    va_start(arguments, format);
    auto* const messages = this->messages.get();
    auto const* const options = &this->options[static_cast<std::size_t>(options_depth)];
    engine::format_text_arguments(messages->pending_text, format, arguments);
    va_end(arguments);
    return messages->enqueue(options, &messages->pending_text);
}

void MainCommandQueue::post_glyph_hint(ActionGlyph const& glyph, char const* glyph_format, char const* fallback_message) {
    if (glyph.path.text.empty() || !engine::File::path_exists(glyph.path)) {
        post_message(fallback_message);
        return;
    }
    auto const text = format_action_message(&glyph.path, &glyph.text);
    push_message_options();
    mark_pushed_message_options();
    post_message_format(glyph_format, text.c_str());
    pop_message_options();
}

MainCommandQueue::MainCommandQueue() : messages(std::make_unique<MessageQueue>()) {
    options[0].centered = false;
    options[0].log_message = true;
    options[0].parses_tags = false;
    options[0].duration = 3000;
}

void MainCommandQueue::push_message_options() {
    auto const depth = options_depth;
    if (depth > 2) {
        return;
    }
    auto* const entries = options.data();
    entries[depth + 1] = entries[depth];
    options_depth = options_depth + 1;
}

void MainCommandQueue::mark_pushed_message_options() {
    options[static_cast<std::size_t>(options_depth)].parses_tags = true;
}

void MainCommandQueue::pop_message_options() {
    auto const depth = options_depth - 1;
    if (depth >= 0) {
        options_depth = depth;
    }
}

std::string MainCommandQueue::format_action_message(engine::FilePath const* path, std::string const* text) const {
    constexpr std::int32_t MINIMUM_GLYPH_SIZE = 0x20;
    std::string result;
    if (path->text.empty()) {
        return result;
    }
    auto const* const font = messages->first_shared.get();
    std::int32_t size = font != nullptr ? static_cast<std::int32_t>(static_cast<double>(font->line_height) * 1.4) : 0;
    size = size > MINIMUM_GLYPH_SIZE ? size : MINIMUM_GLYPH_SIZE;
    std::array<char, 20> buffer;
    std::snprintf(buffer.data(), buffer.size(), "%d", size);
    result.append("<img src=\"");
    result.append(path->text);
    result.append("\" width=\"");
    result.append(buffer.data());
    result.append("\" height=\"");
    result.append(buffer.data());
    result.append("\"");
    if (!text->empty()) {
        result.append(" alt=\"");
        result.append(*text);
        result.append("\"");
    }
    result.append(">");
    return result;
}

std::unique_ptr<MainCommandQueue>& MainCommandQueue::instance_owner() {
    static std::unique_ptr<MainCommandQueue> queue;
    return queue;
}

MainCommandQueue* MainCommandQueue::instance() {
    return instance_owner().get();
}
}
