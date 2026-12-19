#include "engine/job_messages.hpp"

#include "engine/file_path_text_less.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/renderer.hpp"
#include "engine/text_format.hpp"

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {

namespace {

struct CursorRevealScope {
    std::int32_t count;

    CursorRevealScope() {
        auto* const renderer = Renderer::instance();
        count = renderer->get_cursor_hide_count();
        for (std::int32_t index = 0; index < count; ++index) {
            renderer->show_cursor();
        }
    }

    ~CursorRevealScope() {
        for (std::int32_t index = 0; index < count; ++index) {
            Renderer::instance()->hide_cursor();
        }
    }

    CursorRevealScope(CursorRevealScope const&) = delete;
    CursorRevealScope& operator=(CursorRevealScope const&) = delete;
};

void show_message_box(char const* title, char const* text, gui::MessageDialogFlag buttons) {
    CursorRevealScope const scope;
    gui::MessageDialog::show_modal(title, text, &buttons);
}

}

void add_job_warning_formatted(JobState& job_state, char const* format, ...) {
    if (job_state.content().warnings_suppressed) {
        return;
    }
    std::string text;
    std::va_list arguments;
    va_start(arguments, format);
    format_text_arguments(text, format, arguments);
    va_end(arguments);
    job_state.add_message(JobMessageLevel::warning, text);
}

void show_job_messages(JobState* job, std::int32_t level) {
    auto& content = job->content();
    for (std::size_t index = 0; index < content.files.size(); ++index) {
        job->log_file(index);
    }
    if (content.has_errors) {
        show_message_box("Error", content.first_error_message.c_str(), gui::MessageDialogFlag::ok | gui::MessageDialogFlag::error_icon);
    } else if (level >= 1 && content.has_warnings) {
        std::string text = "The following warning(s) occured:\n";
        std::uint64_t appended = 0;
        for (auto const& message : content.messages) {
            if (message.level != JobMessageLevel::warning) {
                continue;
            }
            if (appended != 0) {
                text.push_back('\n');
            }
            text.append(message.text);
            ++appended;
            if (appended >= static_cast<std::uint32_t>(level)) {
                break;
            }
        }
        show_message_box("Warning", text.c_str(), gui::MessageDialogFlag::ok | gui::MessageDialogFlag::warning_icon);
    }
    content.files.clear();
    content.file_flags.clear();
}

}
