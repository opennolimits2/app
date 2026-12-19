#include "engine/log_file_console_front_end.hpp"

#include "engine/console.hpp"
#include "engine/console_front_end.hpp"
#include "engine/renderer.hpp"

#include <cstdio>
#include <utility>

namespace engine {
LogFileConsoleFrontEnd::LogFileConsoleFrontEnd(FilePath const& path) {
    try {
        path.get_native_text(native_path);
        replace_file(std::fopen(native_path.c_str(), "w"));
    } catch (...) {
        replace_file(nullptr);
        throw;
    }
}

LogFileConsoleFrontEnd::~LogFileConsoleFrontEnd() {
    replace_file(nullptr);
}

void LogFileConsoleFrontEnd::handle_message(ConsoleMessage const* message) {
    if (message->type != ConsoleMessageType::printed_text) {
        return;
    }
    auto const* const console = message->console;
    auto const* const text = console->pending_text.c_str();
    if (file == nullptr) {
        replace_file(std::fopen(native_path.c_str(), "a"));
        if (file == nullptr) {
            return;
        }
    }
    std::fputs(text, file);
    if (console->log_level == LogLevel::system || console->log_level == LogLevel::network) {
        return;
    }
    replace_file(nullptr);
}

void LogFileConsoleFrontEnd::replace_file(std::FILE* replacement) {
    auto* const previous = std::exchange(file, replacement);
    if (previous != nullptr) {
        std::fclose(previous);
    }
}
}
