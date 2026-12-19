#include "nolimits/element_browser.hpp"

#include "engine/fatal_error.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/application.hpp"
#include "nolimits/environment_browser.hpp"
#include "nolimits/formula_element.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_library.hpp"
#include "nolimits/no_limits2_element.hpp"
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

constexpr std::size_t ELEMENT_BROWSER_INDEX = 3;
constexpr std::int32_t file_system_category_type = -3;
constexpr std::int32_t file_system_priority = 1;
constexpr std::int32_t home_priority = 3;
constexpr std::int32_t library_priority = 2;
constexpr std::int32_t no_priority = 0;

MultiBrowserDialog* element_browser_window(BrowserWindows& windows) {
    return windows[ELEMENT_BROWSER_INDEX].get();
}

MultiBrowserDialog* create_element_browser(BrowserWindows& windows, engine::JobState& job) {
    auto settings_path = application_data_path();
    settings_path.append_component("nolimits2_elementbrowser.xml");
    windows[ELEMENT_BROWSER_INDEX].reset(new MultiBrowserDialog(settings_path));
    auto* dialog = windows[ELEMENT_BROWSER_INDEX].get();
    dialog->load(job);
    if (job.content().has_errors) {
        engine::log_error("Error while creating window: %s\n", job.content().first_error_message.c_str());
        engine::report_error(nullptr, false);
    }
    auto const preview_loader = engine::IntrusivePointer<engine::RefObject>{new ElementPreviewLoader(false)};
    dialog->setup("Select Element...", "All supported element files|*.nl2elem;*.nl2formelem|NoLimits 2 Element File (*.nl2elem)|*.nl2elem|NoLimits 2 Formula-Element File (*.nl2formelem)|*.nl2formelem||", "nolimits::browseelement", preview_loader.get());
    {
        engine::FilePath root;
        dialog->add_file_system_category(file_system_priority, false, "File System", root, file_system_category_type);
    }
    dialog->add_recent_category(no_priority, false);
    dialog->add_favorites_category(no_priority, false);
    dialog->add_home_category(home_priority);
    dialog->add_library_category(multi_browser_library_instance.get(), "Elements", library_priority, true);
    return dialog;
}

}

MultiBrowserDialog* open_element_browser(char const* category, engine::FilePath const& base, bool select_base) {
    engine::JobState job;
    auto& windows = browser_windows;
    auto* dialog = element_browser_window(windows);
    auto select = false;
    if (dialog == nullptr) {
        dialog = create_element_browser(windows, job);
        select = select_base;
    }
    dialog->set_base_category(category, base, select);
    return dialog;
}

template <typename Element>
bool ElementPreviewLoader::read_element_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information,
                                                      engine::IntrusivePointer<engine::Bitmap> Element::*preview_member, std::string Element::*name_member) {
    Element element;
    if (!element.load(&job, &path)) {
        return false;
    }
    auto* const preview = (element.*preview_member).get();
    if (preview != nullptr) {
        information.set_bitmap(preview, false);
    } else {
        auto const fallback = no_preview_image_path();
        engine::gui::BitmapPreviewLoader::read_information(job, fallback, information);
    }
    information.set_summary(element.*name_member);
    return true;
}

bool ElementPreviewLoader::read_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information) {
    std::string extension;
    path.get_extension(extension);
    engine::to_lower(extension);
    if (extension == ".nl2formelem") {
        if (read_element_information<FormulaElement>(job, path, information, &FormulaElement::preview_image, &FormulaElement::name)) {
            return true;
        }
    } else if (extension == ".nl2elem") {
        if (read_element_information<NoLimits2Element>(job, path, information, &NoLimits2Element::preview_image, &NoLimits2Element::name)) {
            return true;
        }
    }
    return BitmapPreviewLoader::read_information(job, no_preview_image_path(), information);
}

}
