#pragma once

#include <cstdarg>
#include <cstdint>

namespace engine {

enum class LogLevel : std::uint8_t {
    discarded = 0,
    detail = 2,
    system = 3,
    verbose = 4,
    notice = 6,
    network = 7,
    warning = 8,
    error = 9,
};

constexpr bool is_log_file_only(LogLevel level) {
    return level == LogLevel::detail || level == LogLevel::system;
}

using LeveledLogFunction = void(LogLevel level, char const* format, ...);
using LogFunction = void(char const* format, ...);

void log_arguments(LogLevel level, char const* format, std::va_list arguments);
void log_leveled(LogLevel level, char const* format, ...);
void log_detail(char const* format, ...);
void log_system(char const* format, ...);
void log_verbose(char const* format, ...);
void log_notice(char const* format, ...);
void log_network(char const* format, ...);
void log_warning(char const* format, ...);
void log_error(char const* format, ...);

LeveledLogFunction* leveled_log();
LogFunction* log_at_level(LogLevel level);

}
