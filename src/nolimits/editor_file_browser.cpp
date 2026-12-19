#include "nolimits/editor_track_panels.hpp"

#include "engine/fatal_error.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "nolimits/application.hpp"
#include "nolimits/environment_browser.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_library.hpp"
#include "nolimits/park_browser.hpp"
#include "nolimits/script_collection.hpp"
#include "nolimits/settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <utility>

namespace nolimits {

namespace {

constexpr std::size_t FILE_BROWSER_INDEX = 12;
constexpr std::int32_t file_system_category_type = -3;
constexpr std::int32_t file_system_priority = 1;
constexpr std::int32_t home_priority = 3;
constexpr std::int32_t library_priority = 2;
constexpr std::int32_t no_priority = 0;

MultiBrowserDialog* file_browser_window(BrowserWindows& windows) {
    return windows[FILE_BROWSER_INDEX].get();
}

MultiBrowserDialog* create_file_browser(BrowserWindows& windows, engine::JobState& job, bool select_base) {
    auto settings_path = application_data_path();
    {
        settings_path.append_component("nolimits2_resourcebrowser.xml");
    }
    windows[FILE_BROWSER_INDEX].reset(new MultiBrowserDialog(settings_path));
    auto* dialog = windows[FILE_BROWSER_INDEX].get();
    dialog->load(job);
    if (job.content().has_errors) {
        engine::log_error("Error while creating window: %s\n", job.content().first_error_message.c_str());
        engine::report_error(nullptr, false);
    }
    {
        engine::FilePath root;
        dialog->add_file_system_category(file_system_priority, false, "File System", root, file_system_category_type);
    }
    dialog->add_recent_category(no_priority, false);
    dialog->add_favorites_category(no_priority, false);
    dialog->add_home_category(home_priority);
    dialog->add_library_category(multi_browser_library_instance.get(), "", library_priority, !select_base);
    return dialog;
}

}

MultiBrowserDialog* obtain_file_browser(char const* category, engine::FilePath const& base, bool select_base) {
    engine::JobState job;
    auto& windows = browser_windows;
    auto* dialog = file_browser_window(windows);
    auto select = false;
    if (dialog == nullptr) {
        dialog = create_file_browser(windows, job, select_base);
        select = select_base;
    }
    dialog->setup("Select Resource File...", "All supported files|*.*||", "nolimits::browseresourcefile", nullptr);
    dialog->set_base_category(category, base, select);
    return dialog;
}

MultiBrowserDialog* open_file_browser(char const* category, engine::FilePath const& base, ScriptParameterType type) {
    MultiBrowserDialog* browser = nullptr;
    if (*base.text.c_str() == '/' || base.protocol_separator() == -1) {
        browser = obtain_file_browser(category, base, true);
    } else {
        engine::FilePath const empty_base;
        browser = obtain_file_browser(nullptr, empty_base, false);
    }
    if (type == ScriptParameterType::resource_video) {
        browser->setup("Select Video File...", video_file_filter(), "nolimits::browseresourcefile", nullptr);
    } else if (type == ScriptParameterType::resource_audio) {
        browser->setup("Select Audio File...", "All supported audio files|*.wav;*.ogg;*.flac|WAV sound file (*.wav)|*.wav|Ogg Vorbis sound file (*.ogg)|*.ogg|FLAC sound file (*.flac)|*.flac||", "nolimits::browseresourcefile", nullptr);
    } else if (type == ScriptParameterType::resource_text) {
        browser->setup("Select Text File...", "Text files (*.txt)|*.txt||", "nolimits::browseresourcefile", nullptr);
    }
    return browser;
}

}
