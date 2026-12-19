#include "nolimits/editor_element_commands.hpp"

#include "engine/gui/gui_dialog.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/element_browser.hpp"
#include "nolimits/formula_element.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/no_limits2_element.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_session.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {

namespace {

constexpr std::int32_t job_message_level = 10;

}

template <typename Element>
void Editor::load_and_add_element(engine::JobState& job, engine::FilePath const& path) {
    Element element;
    if (element.load(&job, &path)) {
        element.add_to_editor(this);
    }
}

void Editor::add_element() {
    if (park == nullptr) {
        return;
    }
    std::vector<engine::FilePath> selected_paths;
    engine::JobState job;
    MultiBrowserDialog* dialog = nullptr;
    {
        auto const base = park_file_path();
        dialog = open_element_browser("Park Base", base, false);
    }
    if (dialog->run(&selected_paths, false) == engine::gui::DialogResult::accepted && !selected_paths.empty()) {
        std::string extension;
        selected_paths.front().get_extension(extension);
        engine::to_lower(extension);
        if (extension == ".nl2elem") {
            load_and_add_element<NoLimits2Element>(job, selected_paths.front());
        } else if (extension == ".nl2formelem") {
            load_and_add_element<FormulaElement>(job, selected_paths.front());
        }
    }
    engine::show_job_messages(&job, job_message_level);
}

}
