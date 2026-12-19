#include "nolimits/material_browser.hpp"

#include "engine/fatal_error.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/shader_program.hpp"
#include "nolimits/application.hpp"
#include "nolimits/environment_browser.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_library.hpp"
#include "nolimits/park_browser.hpp"
#include "nolimits/settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <utility>

namespace nolimits {
namespace {
constexpr std::size_t MATERIAL_BROWSER_INDEX = 13;
constexpr std::int32_t file_system_category_type = -3;
constexpr std::int32_t library_category_type = 4;
constexpr std::int32_t NO_CATEGORY_INDEX = -1;
constexpr std::int32_t file_system_priority = 1;
constexpr std::int32_t home_priority = 3;
constexpr std::int32_t library_priority = 2;
constexpr std::int32_t no_priority = 0;
}

bool MaterialPreviewLoader::read_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information) {
    auto const program = engine::make_shader_program();
    if (program->load(job, path)) {
        auto previewed = false;
        if (!program->preview.text.empty()) {
            previewed = BitmapPreviewLoader::read_information(job, program->preview, information);
        }
        information.set_summary(program->description);
        if (previewed) {
            return true;
        }
    }
    return BitmapPreviewLoader::read_information(job, no_preview_image_path(), information);
}

MultiBrowserDialog* open_material_browser(bool with_library_category, char const* category, engine::FilePath const& base, bool select_base) {
    engine::JobState job;
    auto& window = browser_windows[MATERIAL_BROWSER_INDEX];
    auto select = false;
    if (window == nullptr) {
        auto settings_path = application_data_path();
        settings_path.append_component("nolimits2_materialbrowser.xml");
        window.reset(new MultiBrowserDialog(settings_path));
        window->load(job);
        if (job.content().has_errors) {
            engine::log_error("Error while creating window: %s\n", job.content().first_error_message.c_str());
            engine::report_error(nullptr, false);
        }
        {
            engine::IntrusivePointer<engine::RefObject> const preview_loader{new MaterialPreviewLoader(false)};
            window->setup("Select NL2Material file...", "NoLimits 2 Material file (*.nl2mat)|*.nl2mat||", "nolimits::browsematerialfile", preview_loader.get());
        }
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
    if (with_library_category) {
        if (dialog->category_index_of_type(library_category_type) == NO_CATEGORY_INDEX) {
            auto const index = dialog->add_library_category(multi_browser_library_instance.get(), "Materials", library_priority, !select_base);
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
