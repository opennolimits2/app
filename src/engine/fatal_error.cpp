#include "engine/fatal_error.hpp"
#include "engine/renderer.hpp"

#include "engine/background_job.hpp"
#include "engine/native_console_front_end.hpp"
#include "engine/console_front_end.hpp"
#include "engine/engine_init_parameters.hpp"
#include "engine/engine_option.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace engine {

void report_error(char const* message, bool fatal) {
    fatal_error_reported = true;
    if (message != nullptr) {
        log_leveled(LogLevel::detail, "%s", "terminate called!\n");
        log_error("FATAL ERROR: %s\n", message);
    }
    {
        JobState job;
        finish_background_jobs(job, true);
        prune_expired_weak_references(true);
    }
    wait_for_background_jobs(3000);
    if (auto* const renderer = Renderer::instance(); renderer != nullptr) {
        renderer->destroy_window(true);
    }
    if (auto* const console = native_console().get(); console != nullptr) {
        static_cast<NativeConsoleFrontEnd*>(console)->show();
    }
    if (!fatal_error_message_box_suppressed) {
        if (message == nullptr) {
            System::show_message_box(System::MessageBoxStyle::critical, EngineInitParameters::instance().fatal_error_title.c_str(),
                                     "The application will quit now.");
        } else {
            std::string text;
            format_text(text, "The application failed with:\n%s\nThe application will quit now.", message);
            System::show_message_box(System::MessageBoxStyle::critical, EngineInitParameters::instance().fatal_error_title.c_str(), text.c_str());
        }
    }
    if (auto* const console = native_console().get(); console != nullptr) {
        static_cast<NativeConsoleFrontEnd*>(console)->close();
    }
    if (fatal) {
        std::fflush(nullptr);
        std::_Exit(0);
    }
    std::abort();
}

}
