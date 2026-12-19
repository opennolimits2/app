#include "engine/model_loader.hpp"

#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/text_format.hpp"

#include <cstdarg>
#include <string>

namespace engine {


void log_model_loader_message(ModelLoader const* loader, char const* format, ...) {
    if (!loader->verbose) {
        return;
    }
    std::va_list arguments;
    va_start(arguments, format);
    std::string message;
    format_text_arguments(message, format, arguments);
    std::string line;
    if (!loader->file_path.text.empty()) {
        line = loader->file_path.text;
        line.append(": ");
    }
    line.append(message.data(), message.size());
    line.append("\n");
    log_leveled(loader->log_level, "%s", line.c_str());
    va_end(arguments);
}

void ModelLoader::report_error(JobState& job, char const* format, ...) const {
    std::string message;
    std::va_list arguments;
    va_start(arguments, format);
    format_text_arguments(message, format, arguments);
    va_end(arguments);
    if (file_path.text.empty()) {
        job.add_error_formatted("%s", message.c_str());
        return;
    }
    job.add_path_error_formatted(file_path, "%s", message.c_str());
    job.add_file_failure(file_path, false);
}

}
