#include "engine/gui/gui_console_window.hpp"

#include "engine/console.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_console_alert.hpp"
#include "engine/gui/gui_console_front_end.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/scroll_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/wide_text.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::gui {

namespace {

constexpr std::size_t MAXIMUM_TEXT_LENGTH = 0x7ffffffe;

}

void GuiConsoleWindow::apply_skin(Skin* applied) {
    GUIObject::apply_skin(applied);
    std::atomic_ref{output_changed}.store(true);
}

void GuiConsoleWindow::console_changed(Console* console) {
    console_mutex().lock();
    auto has_error = false;
    auto has_warning = false;
    for (auto index = static_cast<std::int32_t>(console->lines.size()) - 1; index != -1; --index) {
        auto const level = console->line_at(index)->level;
        if (is_log_file_only(level)) {
            continue;
        }
        has_error = level == LogLevel::error;
        has_warning = level == LogLevel::warning;
        break;
    }
    console_mutex().unlock();
    std::atomic_ref{output_changed}.store(true);
    auto alerts = ConsoleAlert{};
    if (has_error) {
        alerts |= ConsoleAlert::error;
    }
    if (has_warning) {
        alerts |= ConsoleAlert::warning;
    }
    if (alerts == ConsoleAlert{}) {
        return;
    }
    if (alerts == (ConsoleAlert::error | ConsoleAlert::warning)) {
        std::atomic_ref{alert_flags}.store(static_cast<std::uint8_t>(alerts));
        return;
    }
    std::atomic_ref{alert_flags}.fetch_or(static_cast<std::uint8_t>(alerts));
}

bool GuiConsoleWindow::handle_pressed(GUIObject* source) {
    if (!source->has_identifier("clear.button")) {
        return false;
    }
    console_mutex().lock();
    if (auto* console = console_instance.get(); console != nullptr) {
        console->clear();
    }
    console_mutex().unlock();
    std::atomic_ref{output_changed}.store(true);
    return true;
}

void GuiConsoleWindow::update(std::int32_t) {
    auto const changed = std::atomic_ref{output_changed}.exchange(false);
    std::atomic_ref{alert_flags}.store(0);
    if (!changed) {
        return;
    }
    auto const dark_skin = is_dark_skin();
    auto* const scroll = find_scroll_view("console.scrollview").get();
    auto* const text_field = find_text_field_view("console.textfield").get();
    if (text_field == nullptr) {
        return;
    }
    auto const following_end = scroll != nullptr && scroll->page_size.height + scroll->scroll_position.y >= scroll->content_size.height;
    text_field->clear_style_ranges();
    std::wstring wide_line;
    std::string text;
    console_mutex().lock();
    if (auto* console = console_instance.get(); console != nullptr) {
        auto const line_count = static_cast<std::int32_t>(console->lines.size());
        auto offset = std::size_t{0};
        for (auto index = std::int32_t{0}; index < line_count; ++index) {
            auto const* line = console->line_at(index);
            if (is_log_file_only(line->level)) {
                continue;
            }
            assign_wide_from_utf8(wide_line, line->text.c_str());
            text_field->remove_rejected_characters(wide_line);
            auto const length = wide_line.size();
            if (length > MAXIMUM_TEXT_LENGTH || length + offset > MAXIMUM_TEXT_LENGTH) {
                continue;
            }
            text += utf8_from_wide(wide_line);
            text_field->add_style_range(static_cast<std::int32_t>(offset), static_cast<std::int32_t>(length),
                                        console_level_color(line->level, dark_skin));
            offset += length;
        }
    }
    console_mutex().unlock();
    text_field->set_string_value_checked(text.c_str());
    if (scroll != nullptr && following_end) {
        Point const target = {.x = 0, .y = scroll->content_size.height};
        scroll->scroll_to(&target);
    }
}

GuiConsoleWindow::~GuiConsoleWindow() {
    remove_console_front_end(front_end.get());
    front_end->set_window(nullptr);
}

GuiConsoleWindow::GuiConsoleWindow() {
    JobState job;
    {
        engine::FilePath const path("base:data/gui/nl3d/console.xml");
        if (Window::load(job, path, object_event_callback.get(), window_event_callback.get())) {
            set_modal(false);
        }
    }
    set_reachable_under_modal(true);
    front_end.reset(new GuiConsoleFrontEnd());
    front_end->set_window(this);
    add_console_front_end(front_end.get());
    set_fires_update_events(true);
}

}
