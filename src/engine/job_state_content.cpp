#include "engine/job_state.hpp"

#include "engine/gui/gui_progress_dialog.hpp"
#include "engine/job_progress_step.hpp"

namespace engine {
JobMessageLevel JobStateContent::error_or_warning_level() const {
    return errors_as_warnings ? JobMessageLevel::warning : JobMessageLevel::error;
}

bool JobStateContent::ignores_errors() const {
    return quiet || (errors_as_warnings && warnings_suppressed);
}

void JobStateContent::report_progress() {
    if (progress_window == nullptr) {
        return;
    }
    char const* text = nullptr;
    auto scale = 1.0;
    auto total = 0.0;
    for (auto* const step : progress_steps) {
        auto& content = step->content();
        if (!content.text.empty()) {
            text = content.text.c_str();
        }
        scale *= content.scale;
        total = scale * content.progress + total;
    }
    if (text != nullptr) {
        progress_window->set_text(text);
    }
    if (!(total > progress)) {
        return;
    }
    progress = total;
    progress_window->set_progress(total);
}

void JobStateContent::close_progress_window() {
    if (progress_window == nullptr) {
        return;
    }
    progress_window->request_close(false);
    progress_window.reset();
}
}
