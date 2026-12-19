#pragma once

#include "engine/date_time.hpp"
#include "engine/error_object.hpp"
#include "engine/file_path.hpp"
#include "engine/file_path_text_less.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace engine::gui {
struct ProgressDialog;
}

namespace engine {
struct File;
struct JobProgressStep;
enum class AlphaType : std::uint8_t;

enum class JobMessageLevel : std::uint8_t {
    plain = 0,
    warning = 1,
    error = 2,
};

struct JobFile {
    FilePath path;
    std::vector<FilePath> used_in;
    bool quiet = false;
};

struct JobMessage {
    JobMessageLevel level = JobMessageLevel::plain;
    std::string text;
    std::vector<FilePath> used_in;
};

using JobFileFlags = std::map<FilePath, bool, FilePathTextLess>;
using JobModificationTimes = std::map<FilePath, DateTime, FilePathTextLess>;

using JobFileStates = std::map<FilePath, AlphaType, FilePathTextLess>;

struct JobStateContent {
    std::vector<JobFile> files;
    JobFileFlags file_flags;
    JobModificationTimes modification_times;
    JobFileStates file_states;
    std::vector<JobMessage> messages;
    std::vector<FilePath> used_in;
    std::string first_error_message;
    std::string last_error_message;
    IntrusivePointer<gui::ProgressDialog> progress_window;
    std::vector<JobProgressStep*> progress_steps;
    double progress = 0;
    bool logs_files = true;
    bool errors_as_warnings = false;
    bool warnings_suppressed = false;
    bool quiet = false;
    bool keeps_progress_window = false;
    bool logs_new_messages = true;
    bool logs_used_in = false;
    bool logs_messages = false;
    bool progress_window_suppressed = false;
    bool has_errors = false;
    bool has_warnings = false;

    JobMessageLevel error_or_warning_level() const;
    bool ignores_errors() const;
    void report_progress();
    void close_progress_window();
};

struct JobState {
    JobStateContent state_content;

    JobState();
    ~JobState();
    JobState(JobState const&) = delete;
    JobState& operator=(JobState const&) = delete;

    JobStateContent& content();
    JobStateContent const& content() const;
    void clear_messages();
    void add_message(JobMessageLevel level, std::string& text);
    void add_error_formatted(char const* format, ...);
    void add_error_object(char const* text, ErrorObjectReference const& error);
    void add_load_error(ErrorObjectReference const& error);
    void add_path_error_formatted(FilePath const& path, char const* format, ...);
    void add_message_formatted(char const* format, ...);
    void add_error(char const* text);
    JobProgressStep begin_progress_step(std::uint64_t total_count);
    bool is_failed_file(FilePath const& path);
    bool cached_alpha_type(FilePath const& path, AlphaType* type);
    void cache_alpha_type(FilePath const& path, AlphaType type);
    bool modification_time(FilePath const& path, DateTime* time);
    bool capture_system_error();
    IntrusivePointer<File> open_file(FilePath const& path, bool quiet);
    void add_file_failure(FilePath const& path, bool quiet);
    void log_file(std::size_t index);
    void log_files();
    void close_progress();
    void log_new_message(JobStateContent const& content, JobMessageLevel level, std::string const& text) const;
    bool is_cancel_requested() const;
    void set_progress_text(char const* text);
    bool progress_visible() const;
    void set_progress_fade(float fade);
    static void describe_used_in(std::string& text, std::vector<FilePath> const& used_in);

private:
    static void log_message_text(JobMessageLevel level, char const* text);
};

}
