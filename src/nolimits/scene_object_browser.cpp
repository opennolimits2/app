#include "nolimits/editor_scenery_commands.hpp"
#include "nolimits/scenery_preview_loader.hpp"

#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "nolimits/application.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/environment_browser.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_library.hpp"
#include "nolimits/park_browser.hpp"
#include "nolimits/settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <string>
#include <utility>

namespace nolimits {

namespace {

constexpr std::size_t SCENE_OBJECT_BROWSER_INDEX = 4;
constexpr std::int32_t file_system_category_type = -3;
constexpr std::int32_t file_system_priority = 1;
constexpr std::int32_t home_priority = 3;
constexpr std::int32_t library_priority = 2;
constexpr std::int32_t no_priority = 0;
constexpr std::int32_t native_scene_object_format = 1;

MultiBrowserDialog* scene_object_browser_window(BrowserWindows& windows) {
    return windows[SCENE_OBJECT_BROWSER_INDEX].get();
}

}

MultiBrowserDialog* open_scene_object_browser(char const* category, engine::FilePath const& base, bool has_park,
                                                bool native_format_only) {
    engine::JobState job;
    std::int32_t const formats = native_format_only ? native_scene_object_format : -1;
    auto const filter = scene_object_file_filter(&formats);
    auto& windows = browser_windows;
    auto* dialog = scene_object_browser_window(windows);
    auto select = false;
    if (dialog == nullptr) {
        select = has_park;
        auto settings_path = application_data_path();
        settings_path.append_component("nolimits2_scenerybrowser.xml");
        windows[SCENE_OBJECT_BROWSER_INDEX].reset(new MultiBrowserDialog(settings_path));
        dialog = windows[SCENE_OBJECT_BROWSER_INDEX].get();
        dialog->load(job);
        if (job.content().has_errors) {
            engine::log_error("Error while creating window: %s\n", job.content().first_error_message.c_str());
            engine::report_error(nullptr, false);
        }
        {
            auto const loader = engine::IntrusivePointer<engine::RefObject>{new SceneryPreviewLoader(false)};
            dialog->setup("Select Scene Object...", filter.c_str(), "nolimits::browsescenery", loader.get());
            {
                engine::FilePath root;
                dialog->add_file_system_category(file_system_priority, false, "File System", root, file_system_category_type);
            }
            dialog->add_recent_category(no_priority, false);
            dialog->add_favorites_category(no_priority, false);
            dialog->add_home_category(home_priority);
            dialog->add_library_category(multi_browser_library_instance.get(), "Scene Objects", library_priority, !has_park);
        }
    }
    dialog->set_base_category(category, base, select);
    dialog->set_file_filters(filter.c_str());
    return dialog;
}

}
