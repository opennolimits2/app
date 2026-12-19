#include "nolimits/texture_browser.hpp"

#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "nolimits/application.hpp"
#include "engine/gui/bitmap_preview_loader.hpp"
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
#include <utility>

namespace nolimits {

namespace {

constexpr std::size_t TEXTURE_BROWSER_INDEX = 1;
constexpr std::int32_t file_system_category_type = -3;
constexpr std::int32_t file_system_priority = 1;
constexpr std::int32_t home_priority = 3;
constexpr std::int32_t library_priority = 2;
constexpr std::int32_t no_priority = 0;

MultiBrowserDialog* texture_browser_window(BrowserWindows& windows) {
    return windows[TEXTURE_BROWSER_INDEX].get();
}

MultiBrowserDialog* create_texture_browser(BrowserWindows& windows, bool select_base) {
    engine::JobState job;
    auto settings_path = application_data_path();
    settings_path.append_component("nolimits2_texturebrowser.xml");
    windows[TEXTURE_BROWSER_INDEX].reset(new MultiBrowserDialog(settings_path));
    auto* dialog = windows[TEXTURE_BROWSER_INDEX].get();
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
    dialog->add_library_category(multi_browser_library_instance.get(), "Textures", library_priority, !select_base);
    return dialog;
}

}

MultiBrowserDialog* open_texture_browser(char const* category, engine::FilePath const* base, bool select_base, bool preview_enabled, bool bitmap_only,
                                           bool portable_only) {
    auto& windows = browser_windows;
    auto* dialog = texture_browser_window(windows);
    auto select = false;
    if (dialog == nullptr) {
        dialog = create_texture_browser(windows, select_base);
        select = select_base;
    }
    engine::IntrusivePointer<engine::gui::BitmapPreviewLoader> const icon_loader{new engine::gui::BitmapPreviewLoader(true)};
    dialog->setup(bitmap_only ? "Select Bitmap..." : "Select Texture...", bitmap_file_filter(portable_only), "nolimits::browsetexture", icon_loader.get());
    dialog->set_base_category(category, *base, select);
    dialog->set_preview_enabled(preview_enabled);
    return dialog;
}

}
