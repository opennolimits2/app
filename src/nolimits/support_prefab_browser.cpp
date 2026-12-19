#include "nolimits/editor_support_panels.hpp"

#include "engine/fatal_error.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "nolimits/application.hpp"
#include "nolimits/environment_browser.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_library.hpp"
#include "nolimits/park_browser.hpp"
#include "nolimits/support_prefab_preview_loader.hpp"
#include "nolimits/user_interface.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <utility>

namespace nolimits {

namespace {

constexpr std::size_t SUPPORT_PREFAB_BROWSER_INDEX = 11;
constexpr std::int32_t file_system_category_type = -3;
constexpr std::int32_t library_category_type = 4;
constexpr std::int32_t NO_CATEGORY_INDEX = -1;
constexpr std::int32_t file_system_priority = 1;
constexpr std::int32_t home_priority = 3;
constexpr std::int32_t library_priority = 2;
constexpr std::int32_t no_priority = 0;

}

MultiBrowserDialog* open_support_prefab_browser(bool library_enabled, char const* category, engine::FilePath const& base, bool select_base,
                                                  bool shows_protocol_paths) {
    engine::JobState job;
    auto& window = browser_windows[SUPPORT_PREFAB_BROWSER_INDEX];
    auto select = false;
    if (window == nullptr) {
        auto settings_path = application_data_path();
        settings_path.append_component("nolimits2_prefabbrowser.xml");
        window.reset(new MultiBrowserDialog(settings_path));
        window->load(job);
        if (job.content().has_errors) {
            engine::log_error("Error while creating window: %s\n", job.content().first_error_message.c_str());
            engine::report_error(nullptr, false);
        }
        auto const preview_loader = engine::IntrusivePointer<engine::RefObject>{new SupportPrefabPreviewLoader(false)};
        window->setup("Select Support Prefab file...", "NoLimits 2 Support Prefab file (*.nl2prefab)|*.nl2prefab||", "nolimits::browseprefabfile",
                      preview_loader.get());
        {
            engine::FilePath root;
            window->add_file_system_category(file_system_priority, false, "File System", root, file_system_category_type);
        }
        window->add_recent_category(no_priority, false);
        window->add_favorites_category(no_priority, false);
        window->add_home_category(home_priority);
        select = select_base;
    }
    auto* const dialog = window.get();
    if (library_enabled) {
        if (dialog->category_index_of_type(library_category_type) == NO_CATEGORY_INDEX) {
            auto const index = dialog->add_library_category(multi_browser_library_instance.get(), "Supports/Prefabs", library_priority, !select_base);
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
    dialog->set_shows_protocol_paths(shows_protocol_paths);
    return dialog;
}

}
