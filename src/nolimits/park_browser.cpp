#include "nolimits/park_browser.hpp"

#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "nolimits/application.hpp"
#include "nolimits/joined_text.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_file_system_category.hpp"
#include "nolimits/multi_browser_library.hpp"
#include "nolimits/park_preview_loader.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/version.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace nolimits {

namespace {

constexpr std::size_t PARK_BROWSER_INDEX = 0;
constexpr std::uint8_t packages_only_mode = 0x2;
constexpr std::int32_t file_system_category_type = -3;
constexpr std::int32_t NO_CATEGORY_INDEX = -1;
constexpr std::int32_t file_system_priority = 1;
constexpr std::int32_t shortcut_category_priority = 2;
constexpr std::int32_t library_priority = 3;
constexpr std::int32_t no_priority = 0;

}

std::unique_ptr<MultiBrowserFileSystemCategory> create_file_system_category(char const* name, engine::FilePath const& root, bool leaves_root,
                                                                              bool resets_to_root, bool shows_root) {
    return std::make_unique<MultiBrowserFileSystemCategory>(name, root, leaves_root, resets_to_root, shows_root);
}

MultiBrowserDialog* obtain_park_browser(std::uint8_t const* mode) {
    auto const flags = *mode;
    auto& window = browser_windows[PARK_BROWSER_INDEX];
    if (window != nullptr && park_browser_initialized == flags) {
        return window.get();
    }
    if (window == nullptr) {
        engine::JobState job;
        auto settings_path = application_data_path();
        settings_path.append_component("nolimits2_parkbrowser.xml");
        window.reset(new MultiBrowserDialog(settings_path));
        window->load(job);
        if (job.content().has_errors) {
            engine::log_error("Error while creating window: %s\n", job.content().first_error_message.c_str());
            engine::report_error(nullptr, false);
        }
        engine::FilePath root;
        window->add_file_system_category(file_system_priority, false, "File System", root, file_system_category_type);
        window->add_recent_category(no_priority, false);
        window->add_favorites_category(no_priority, false);
        window->add_home_category(shortcut_category_priority);
        if (!desktop_directory().text.empty()) {
            auto desktop = create_file_system_category("Desktop", desktop_directory(), true, true, true);
            desktop->set_searchable(0.8f, true);
            window->add_category(std::move(desktop), shortcut_category_priority, false);
        }
        if (!downloads_directory().text.empty()) {
            auto downloads = create_file_system_category("Downloads", downloads_directory(), false, false, true);
            downloads->set_remembered_path_key("downloads");
            downloads->set_searchable(0.8f, true);
            window->add_category(std::move(downloads), shortcut_category_priority, false);
        }
        window->add_library_category(multi_browser_library_instance.get(), "Parks", library_priority, true);
        if (window->selected_category_setting != NO_CATEGORY_INDEX) {
            window->select_remembered_category();
        }
        window->clear_modified();
    }
    park_browser_initialized = flags;
    auto const preview_loader = create_park_preview_loader(false, nullptr);
    static constexpr auto PACKAGE_FILTER = joined_text(application_name, " Package (*.nl2pkg)|*.nl2pkg||");
    static constexpr auto PARK_AND_PACKAGE_FILTER = joined_text("All supported files|*.nl2park;*.nl2pkg|", application_name, " Parkfile (*.nl2park)|*.nl2park|",
                                                                application_name, " Package (*.nl2pkg)|*.nl2pkg||");
    auto const packages_only = (flags & packages_only_mode) != 0;
    window->setup(packages_only ? "Select Park Package..." : "Select Park...", packages_only ? PACKAGE_FILTER.data() : PARK_AND_PACKAGE_FILTER.data(),
                  "nolimits::browsepark", preview_loader.get());
    return window.get();
}

}
