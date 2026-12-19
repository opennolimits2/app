#include "nolimits/script_browser.hpp"

#include "engine/fatal_error.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "nolimits/application.hpp"
#include "nolimits/environment_browser.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_library.hpp"
#include "nolimits/park_browser.hpp"
#include "nolimits/script_preview_loader.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/user_interface.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <utility>

namespace nolimits {

namespace {

constexpr std::size_t SCRIPT_BROWSER_INDEX = 10;
constexpr std::int32_t file_system_category_type = -3;
constexpr std::int32_t library_category_type = 4;
constexpr std::int32_t NO_CATEGORY_INDEX = -1;
constexpr std::int32_t file_system_priority = 1;
constexpr std::int32_t home_priority = 3;
constexpr std::int32_t library_priority = 2;
constexpr std::int32_t no_priority = 0;

MultiBrowserDialog* script_browser_window(BrowserWindows& windows) {
    return windows[SCRIPT_BROWSER_INDEX].get();
}

MultiBrowserDialog* create_script_browser(BrowserWindows& windows, engine::JobState& job) {
    auto settings_path = application_data_path();
    settings_path.append_component("nolimits2_scriptbrowser.xml");
    windows[SCRIPT_BROWSER_INDEX].reset(new MultiBrowserDialog(settings_path));
    auto* dialog = windows[SCRIPT_BROWSER_INDEX].get();
    dialog->load(job);
    if (job.content().has_errors) {
        engine::log_error("Error while creating window: %s\n", job.content().first_error_message.c_str());
        engine::report_error(nullptr, false);
    }
    engine::IntrusivePointer<engine::RefObject> const preview_loader{new ScriptPreviewLoader(false)};
    dialog->setup("Select Script Description file...", script_file_filter(), "nolimits::browsescriptfile", preview_loader.get());
    {
        engine::FilePath root;
        dialog->add_file_system_category(file_system_priority, false, "File System", root, file_system_category_type);
    }
    dialog->add_recent_category(no_priority, false);
    dialog->add_favorites_category(no_priority, false);
    dialog->add_home_category(home_priority);
    return dialog;
}

}

MultiBrowserDialog* open_script_browser(bool library_enabled, char const* category, engine::FilePath const& base, bool select_base) {
    engine::JobState job;
    auto& windows = browser_windows;
    auto* dialog = script_browser_window(windows);
    auto select = false;
    if (dialog == nullptr) {
        dialog = create_script_browser(windows, job);
        select = select_base;
    }
    if (library_enabled) {
        if (dialog->category_index_of_type(library_category_type) == NO_CATEGORY_INDEX) {
            auto const index = dialog->add_library_category(multi_browser_library_instance.get(), "Scripts", library_priority, !select_base);
            dialog->category_at(index)->type = library_category_type;
        }
    } else {
        auto const index = dialog->category_index_of_type(library_category_type);
        if (index != NO_CATEGORY_INDEX) {
            dialog->remove_category(index);
        }
    }
    dialog->set_base_category(category, base, select);
    if (dialog->current_category_index() == NO_CATEGORY_INDEX) {
        dialog->select_default_category();
    }
    return dialog;
}

}
