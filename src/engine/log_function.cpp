#include "engine/log_function.hpp"

#include "engine/console.hpp"
#include "engine/console_front_end.hpp"
#include "engine/engine_option.hpp"
#include "engine/text_format.hpp"

#include <cstdarg>
#include <string>

namespace engine {

namespace {

void remove_carriage_returns(std::string& text) {
    for (auto index = text.size(); index > 0; --index) {
        if (text[index - 1] == '\r') {
            text.erase(index - 1, 1);
        }
    }
}

void print_to_console(LogLevel level, char const* format, std::va_list arguments) {
    auto* const console = console_instance.get();
    if (console == nullptr) {
        return;
    }
    format_text_arguments(console->pending_text, format, arguments);
    console->log_level = level;
    remove_carriage_returns(console->pending_text);
    console->print_text();
}

}

void log_arguments(LogLevel level, char const* format, std::va_list arguments) {
    if (level < LogLevel::detail) {
        return;
    }
    if (level == LogLevel::verbose && !verbose_log_option) {
        return;
    }
    auto& mutex = console_mutex();
    mutex.lock();
    try {
        print_to_console(level, format, arguments);
    } catch (...) {
        mutex.unlock();
        throw;
    }
    mutex.unlock();
}

void log_leveled(LogLevel level, char const* format, ...) {
    std::va_list arguments;
    va_start(arguments, format);
    log_arguments(level, format, arguments);
    va_end(arguments);
}

void log_detail(char const* format, ...) {
    std::va_list arguments;
    va_start(arguments, format);
    log_arguments(LogLevel::detail, format, arguments);
    va_end(arguments);
}

void log_system(char const* format, ...) {
    std::va_list arguments;
    va_start(arguments, format);
    log_arguments(LogLevel::system, format, arguments);
    va_end(arguments);
}

void log_verbose(char const* format, ...) {
    std::va_list arguments;
    va_start(arguments, format);
    log_arguments(LogLevel::verbose, format, arguments);
    va_end(arguments);
}

void log_notice(char const* format, ...) {
    std::va_list arguments;
    va_start(arguments, format);
    log_arguments(LogLevel::notice, format, arguments);
    va_end(arguments);
}

void log_network(char const* format, ...) {
    std::va_list arguments;
    va_start(arguments, format);
    log_arguments(LogLevel::network, format, arguments);
    va_end(arguments);
}

void log_warning(char const* format, ...) {
    std::va_list arguments;
    va_start(arguments, format);
    log_arguments(LogLevel::warning, format, arguments);
    va_end(arguments);
}

void log_error(char const* format, ...) {
    std::va_list arguments;
    va_start(arguments, format);
    log_arguments(LogLevel::error, format, arguments);
    va_end(arguments);
}

LeveledLogFunction* leveled_log() {
    return &log_leveled;
}

LogFunction* log_at_level(LogLevel level) {
    switch (level) {
    case LogLevel::detail:
        return &log_detail;
    case LogLevel::system:
        return &log_system;
    case LogLevel::verbose:
        return &log_verbose;
    case LogLevel::notice:
        return &log_notice;
    case LogLevel::network:
        return &log_network;
    case LogLevel::warning:
        return &log_warning;
    default:
        return &log_error;
    }
}

}
