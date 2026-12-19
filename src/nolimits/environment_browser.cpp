#include "nolimits/environment_browser.hpp"

#include "engine/fatal_error.hpp"
#include "engine/file.hpp"
#include "engine/log_function.hpp"
#include "nolimits/application.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/environment_settings_dialog.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_file_system_category.hpp"
#include "nolimits/multi_browser_library.hpp"
#include "nolimits/park_browser.hpp"
#include "nolimits/settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <utility>

namespace nolimits {
namespace {
constexpr std::size_t ENVIRONMENT_BROWSER_INDEX = 2;
constexpr std::int32_t file_system_category_type = -3;
constexpr std::int32_t base_category_type = 1;
constexpr std::int32_t library_category_type = 4;
constexpr std::int32_t NO_CATEGORY_INDEX = -1;
constexpr std::int32_t file_system_priority = 1;
constexpr std::int32_t home_priority = 3;
constexpr std::int32_t library_priority = 2;
constexpr std::int32_t base_priority = 4;
constexpr std::int32_t no_priority = 0;

MultiBrowserDialog* environment_browser_window(BrowserWindows& windows) {
    return windows[ENVIRONMENT_BROWSER_INDEX].get();
}

MultiBrowserDialog* create_environment_browser(BrowserWindows& windows, engine::JobState& job) {
    auto settings_path = application_data_path();
    settings_path.append_component("nolimits2_environmentbrowser.xml");
    windows[ENVIRONMENT_BROWSER_INDEX].reset(new MultiBrowserDialog(settings_path));
    auto* dialog = windows[ENVIRONMENT_BROWSER_INDEX].get();
    dialog->load(job);
    if (job.content().has_errors) {
        engine::log_error("Error while creating window: %s\n", job.content().first_error_message.c_str());
        engine::report_error(nullptr, false);
    }
    auto const preview_loader = create_environment_preview_loader();
    dialog->setup("Select Environment...", environment_file_filter(), "nolimits::browseenvironment", preview_loader.get());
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

bool EnvironmentPreviewLoader::read_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information) {
    Environment environment;
    auto summarize = false;
    if (engine::File::path_exists(path) && environment.load(job, path)) {
        summarize = true;
        if (!environment.preview_path.text.empty()) {
            if (BitmapPreviewLoader::read_information(job, environment.preview_path, information)) {
                information.set_summary(environment.description);
                return true;
            }
        }
    }
    auto const read = BitmapPreviewLoader::read_information(job, no_preview_image_path(), information);
    if (summarize) {
        information.set_summary(environment.description);
    }
    return read;
}

engine::IntrusivePointer<engine::RefObject> create_environment_preview_loader() {
    return engine::IntrusivePointer<engine::RefObject>{new EnvironmentPreviewLoader(false)};
}

void MultiBrowserDialog::set_base_category(char const* category, engine::FilePath const& base, bool select) {
    if (category == nullptr) {
        return;
    }
    auto const existing = category_index_of_type(base_category_type);
    if (existing != NO_CATEGORY_INDEX) {
        select = current_category_index() == existing;
        remove_category(existing);
    }
    if (base.text.empty()) {
        return;
    }
    auto created = create_file_system_category(category, base, false, true, true);
    created->type = base_category_type;
    created->set_searchable(1.2f, true);
    add_category(std::move(created), base_priority, select);
}

MultiBrowserDialog* open_environment_browser(bool library_enabled, char const* category, engine::FilePath const& base, bool select_base) {
    engine::JobState job;
    auto& windows = browser_windows;
    auto* dialog = environment_browser_window(windows);
    auto select = false;
    if (dialog == nullptr) {
        dialog = create_environment_browser(windows, job);
        select = select_base;
    }
    if (library_enabled) {
        if (dialog->category_index_of_type(library_category_type) == NO_CATEGORY_INDEX) {
            auto const index = dialog->add_library_category(multi_browser_library_instance.get(), "Environments", library_priority, !select_base);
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
