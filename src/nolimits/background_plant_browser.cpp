#include "nolimits/background_plant_browser.hpp"

#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/application.hpp"
#include "nolimits/background.hpp"
#include "nolimits/background_plant_slot.hpp"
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
constexpr std::size_t BACKGROUND_PLANT_BROWSER_INDEX = 5;
constexpr std::int32_t file_system_category_type = -3;
constexpr std::int32_t file_system_priority = 1;
constexpr std::int32_t home_priority = 3;
constexpr std::int32_t library_priority = 2;
constexpr std::int32_t no_priority = 0;

}

bool BackgroundPlantPreviewLoader::read_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information) {
    std::string extension;
    BackgroundPlantSlot slot;
    auto succeeded = false;
    auto failed = false;
    if (!path.text.empty()) {
        path.get_extension(extension);
        engine::to_lower(extension);
        if (extension == ".nl2bgp" && slot.load(job, path)) {
            if (!slot.preview.text.empty()) {
                succeeded = BitmapPreviewLoader::read_information(job, slot.preview, information);
                failed = !succeeded;
            }
            information.set_summary(slot.description);
        }
    }
    if (!succeeded && !failed) {
        succeeded = BitmapPreviewLoader::read_information(job, no_preview_image_path(), information);
    }
    return succeeded;
}


MultiBrowserDialog* open_background_plant_browser(char const* category, engine::FilePath const& base, bool select_base) {
    engine::JobState job;
    auto& windows = browser_windows;
    auto* dialog = windows[BACKGROUND_PLANT_BROWSER_INDEX].get();
    auto select = false;
    if (dialog == nullptr) {
        select = select_base;
        auto settings_path = application_data_path();
        settings_path.append_component("nolimits2_backgroundplantbrowser.xml");
        windows[BACKGROUND_PLANT_BROWSER_INDEX].reset(new MultiBrowserDialog(settings_path));
        dialog = windows[BACKGROUND_PLANT_BROWSER_INDEX].get();
        dialog->load(job);
        if (job.content().has_errors) {
            engine::log_error("Error while creating window: %s\n", job.content().first_error_message.c_str());
            engine::report_error(nullptr, false);
        }
        {
            engine::IntrusivePointer<engine::RefObject> const loader{new BackgroundPlantPreviewLoader(false)};
            dialog->setup("Select Background Plant...", "NoLimits 2 Background Plant file (*.nl2bgp)|*.nl2bgp||", "nolimits::browsebackgroundplant", loader.get());
            {
                engine::FilePath root;
                dialog->add_file_system_category(file_system_priority, false, "File System", root, file_system_category_type);
            }
            dialog->add_recent_category(no_priority, false);
            dialog->add_favorites_category(no_priority, false);
            dialog->add_home_category(home_priority);
            dialog->add_library_category(multi_browser_library_instance.get(), "Background Plants", library_priority, !select_base);
        }
    }
    dialog->set_base_category(category, base, select);
    return dialog;
}
}
