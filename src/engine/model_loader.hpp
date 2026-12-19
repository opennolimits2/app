#pragma once

#include "engine/file_path.hpp"
#include "engine/log_function.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
struct ModelLoader;
struct JobState;

void log_model_loader_message(ModelLoader const* loader, char const* format, ...);

struct ModelLoader {
    FilePath file_path;
    bool verbose = false;
    LogLevel log_level = LogLevel::verbose;

    template <typename... Arguments>
    void log(char const* format, Arguments... arguments) const {
        log_model_loader_message(this, format, arguments...);
    }
    void report_error(JobState& job, char const* format, ...) const;
};
}
