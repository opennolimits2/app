#include "engine/gui/gui_window_loader.hpp"

#include "engine/fatal_error.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/text_format.hpp"
#include "engine/xml.hpp"

#include <string>

namespace engine::gui {

void report_unexpected_tag(JobState& job, FilePath const& path, XMLTagElement const* element) {
    std::string text;
    format_text(text, "Unexpected tag found: '%s'", element->name.c_str());
    job.add_path_error_formatted(path, "%s", text.c_str());
}

}

namespace engine::gui {

IntrusivePointer<Window> load_window_file(FilePath const& path, RefObject* object_callback, RefObject* window_callback) {
    JobState job;
    WindowStyle const style{};
    auto window = create_window(&style);
    if (!window->load(job, path, object_callback, window_callback)) {
        log_error("FATAL ERROR: Error while creating window: %s\n", job.content().first_error_message.c_str());
        report_error(nullptr, false);
    }
    return window;
}

}
