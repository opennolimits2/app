#include "engine/job_state.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_not_found_error.hpp"
#include "engine/file_path_text_less.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/gui_progress_dialog.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/log_function.hpp"
#include "engine/material_shader.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"

#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {

bool JobState::is_failed_file(FilePath const& path) {
    auto const& failed_files = content().file_flags;
    return failed_files.find(path) != failed_files.end();
}

bool JobState::cached_alpha_type(FilePath const& path, AlphaType* type) {
    auto const& content = this->content();
    if (content.file_flags.find(path) != content.file_flags.end()) {
        return false;
    }
    auto const found = content.file_states.find(path);
    if (found == content.file_states.end()) {
        return false;
    }
    *type = found->second;
    return true;
}

void JobState::cache_alpha_type(FilePath const& path, AlphaType type) {
    if (path.text.empty()) {
        return;
    }
    content().file_states[path] = type;
}

bool JobState::modification_time(FilePath const& path, DateTime* time) {
    if (path.text.empty()) {
        Tools::intern_error("Empty path");
    }
    auto& state = content();
    if (state.file_flags.find(path) != state.file_flags.end()) {
        return false;
    }
    auto& times = state.modification_times;
    auto const cached = times.find(path);
    if (cached != times.end()) {
        *time = cached->second;
        return true;
    }
    auto file = engine::open_file(path);
    if (file == nullptr) {
        auto const error = created_error<FileNotFoundError>(path);
        if (!error->path.text.empty()) {
            add_file_failure(error->path, false);
        }
        add_error_formatted("%s", error->what());
        return false;
    }
    if (!file->get_modification_time(*time)) {
        *time = {};
    }
    times.emplace(path, *time);
    return true;
}

bool JobState::capture_system_error() {
    auto& content = this->content();
    content.last_error_message = System::take_last_error();
    return !content.last_error_message.empty();
}

IntrusivePointer<File> JobState::open_file(FilePath const& path, bool quiet) {
    if (path.text.empty() || is_failed_file(path)) {
        return {};
    }
    auto file = engine::open_file(path);
    if (file != nullptr || !content().logs_files || quiet) {
        return file;
    }
    auto const error = created_error<FileNotFoundError>(path);
    if (!error->path.text.empty()) {
        add_file_failure(error->path, false);
    }
    add_error_formatted("%s", error->what());
    return file;
}

JobStateContent& JobState::content() {
    return state_content;
}

JobStateContent const& JobState::content() const {
    return state_content;
}

JobState::JobState() = default;

JobState::~JobState() {
    auto& state = content();
    if (state.logs_files &&!state.files.empty()) {
        auto const count = state.files.size();
        for (std::size_t index = 0; index < count; ++index) {
            log_file(index);
        }
    }
    if (state.progress_window != nullptr) {
        state.progress_window->set_closes_without_waiting(true);
        if (!state.keeps_progress_window) {
            state.close_progress_window();
        }
    }
}

void JobState::add_file_failure(FilePath const& path, bool quiet) {
    auto& state = content();
    if (path.text.empty()) {
        return;
    }
    auto& flags = state.file_flags;
    auto const found = flags.find(path);
    if (found != flags.end()) {
        if (!quiet && found->second) {
            found->second = false;
        }
        return;
    }
    auto& file = state.files.emplace_back(path, state.used_in, quiet);
    auto& used_paths = file.used_in;
    for (auto count = used_paths.size(); count != 0; --count) {
        auto const index = count - 1;
        auto const& last = used_paths[index];
        if (last.text.empty() || (index != 0 && last.text == used_paths[index - 1].text)) {
            used_paths.erase(used_paths.begin() + static_cast<std::ptrdiff_t>(index));
        }
    }
    flags.emplace(path, quiet);
}

void JobState::log_file(std::size_t index) {
    auto const& files = content().files;
    ASSERT_VECTOR_INDEX(index, files.size());
    std::string failure;
    std::string used_in;
    auto const& file = files[index];
    if (!file.quiet) {
        std::string path_text;
        file.path.get_text(path_text);
        format_text(failure, "Failed file: \"%s\"", path_text.c_str());
        describe_used_in(used_in, file.used_in);
    }
    if (!failure.empty()) {
        log_warning("%s\n", failure.c_str());
    }
    if (!used_in.empty()) {
        log_warning("%s\n", used_in.c_str());
    }
}

void JobState::log_files() {
    auto const count = content().files.size();
    for (std::size_t index = 0; index < count; ++index) {
        log_file(index);
    }
}

void pump_job_progress(JobState* job, bool forced) {
    auto* const window = job->content().progress_window.get();
    if (window == nullptr) {
        return;
    }
    window->pump(forced);
}

void set_job_status(JobState& job, char const* text, JobStatusStyle style) {
    auto& state = job.content();
    if (state.keeps_progress_window || state.progress_window_suppressed ||state.progress_window != nullptr) {
        return;
    }
    state.progress_window.reset(new gui::ProgressDialog(text, style == JobStatusStyle::cancellable,
                                                         style == JobStatusStyle::compact || style == JobStatusStyle::compact_lowered,
                                                         style == JobStatusStyle::compact_lowered));
    state.progress_window->wait_until_shown();
}

bool JobState::progress_visible() const {
    auto const* const window = content().progress_window.get();
    if (window == nullptr || !window->shown) {
        return false;
    }
    return !window->fading_out;
}

void JobState::close_progress() {
    auto& state = content();
    if (state.keeps_progress_window) {
        return;
    }
    state.close_progress_window();
}

void JobState::clear_messages() {
    auto& content = this->content();
    content.messages.clear();
    content.has_errors = false;
    content.has_warnings = false;
}

namespace {
bool has_message(JobStateContent const& content, JobMessageLevel level, std::string const& text) {
    for (auto const& message : content.messages) {
        if (message.level == level && message.text == text) {
            return true;
        }
    }
    return false;
}
}

void JobState::log_message_text(JobMessageLevel level, char const* text) {
    if (level == JobMessageLevel::error) {
        log_leveled(LogLevel::error, "%s\n", text);
        return;
    }
    if (level == JobMessageLevel::warning) {
        log_warning("%s\n", text);
        return;
    }
    log_leveled(LogLevel::notice, "%s\n", text);
}

void JobState::log_new_message(JobStateContent const& content, JobMessageLevel level, std::string const& text) const {
    if (!content.logs_new_messages) {
        return;
    }
    log_message_text(level, text.c_str());
    if (!content.logs_used_in || content.used_in.empty()) {
        return;
    }
    std::string used;
    describe_used_in(used, content.used_in);
    if (!used.empty()) {
        log_message_text(level, used.c_str());
    }
}

void JobState::describe_used_in(std::string& text, std::vector<FilePath> const& used_in) {
    text.clear();
    auto separated = false;
    for (auto position = used_in.rbegin(); position != used_in.rend(); ++position) {
        if (position->text.empty()) {
            continue;
        }
        if (separated) {
            text.push_back('\n');
        }
        text.append("  used in: ");
        std::string path_text;
        position->get_text(path_text);
        text.append(path_text);
        separated = true;
    }
}

void JobState::add_message(JobMessageLevel level, std::string& text) {
    auto& content = this->content();
    if (content.quiet) {
        return;
    }
    if ((level == JobMessageLevel::warning || level == JobMessageLevel::error) && !content.last_error_message.empty()) {
        text.append(" (");
        text.append(content.last_error_message);
        text.push_back(')');
        content.last_error_message.clear();
    }
    if (content.logs_messages) {
        log_detail("%s\n", text.c_str());
    }
    if (has_message(content, level, text)) {
        return;
    }
    log_new_message(content, level, text);
    if (level == JobMessageLevel::error && !content.has_errors) {
        content.first_error_message = text;
        content.has_errors = true;
    }
    if (level == JobMessageLevel::warning) {
        content.has_warnings = true;
    }
    content.messages.push_back(JobMessage{.level = level, .text = text, .used_in = content.used_in});
}

void JobState::add_error_formatted(char const* format, ...) {
    auto const& content = this->content();
    if (content.ignores_errors()) {
        return;
    }
    std::string text;
    std::va_list arguments;
    va_start(arguments, format);
    format_text_arguments(text, format, arguments);
    va_end(arguments);
    add_message(content.error_or_warning_level(), text);
}

void JobState::add_error_object(char const* text, ErrorObjectReference const& error) {
    auto const* const object = error.get();
    if (object == nullptr) {
        add_error_formatted("%s", text);
        return;
    }
    if (!object->path.text.empty()) {
        add_file_failure(object->path, false);
    }
    add_error_formatted("%s (%s)", text, error->what());
}

void JobState::add_load_error(ErrorObjectReference const& error) {
    auto const* const object = error.get();
    if (object == nullptr) {
        return;
    }
    if (!object->path.text.empty()) {
        add_file_failure(object->path, false);
    }
    add_error_formatted("%s", error->what());
}

void JobState::add_path_error_formatted(FilePath const& path, char const* format, ...) {
    auto const& content = this->content();
    if (content.ignores_errors()) {
        return;
    }
    std::string message;
    std::va_list arguments;
    va_start(arguments, format);
    format_text_arguments(message, format, arguments);
    va_end(arguments);
    std::string text;
    path.get_text(text);
    if (!text.empty()) {
        text.append(": ");
    }
    text.append(message);
    add_message(content.error_or_warning_level(), text);
}

void JobState::add_message_formatted(char const* format, ...) {
    if (content().quiet) {
        return;
    }
    std::string text;
    std::va_list arguments;
    va_start(arguments, format);
    format_text_arguments(text, format, arguments);
    va_end(arguments);
    add_message(JobMessageLevel::plain, text);
}

void JobState::add_error(char const* text) {
    if (content().errors_as_warnings) {
        add_job_warning_formatted(*this, "%s", text);
        return;
    }
    add_error_formatted("%s", text);
}

JobProgressStep JobState::begin_progress_step(std::uint64_t total_count) {
    return JobProgressStep(this, total_count);
}

bool JobState::is_cancel_requested() const {
    auto* const window = content().progress_window.get();
    if (window == nullptr) {
        return false;
    }
    return window->cancel_requested;
}

void JobState::set_progress_text(char const* text) {
    if (text == nullptr) {
        return;
    }
    auto* const window = content().progress_window.get();
    if (window == nullptr) {
        return;
    }
    window->set_text(text);
}

void JobState::set_progress_fade(float fade) {
    auto const& state = content();
    if (state.keeps_progress_window || state.progress_window == nullptr) {
        return;
    }
    state.progress_window->fade = fade > 0.0f ? std::fmin(fade, 1.0f) : 0.0f;
}
}
