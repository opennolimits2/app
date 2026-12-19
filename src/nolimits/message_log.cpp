#include "nolimits/message_log.hpp"

#include "engine/log_function.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace nolimits {
void MessageLog::add_error(char const* message) {
    if (std::find(errors.begin(), errors.end(), message) != errors.end()) {
        return;
    }
    errors.emplace_back(message);
    log_error(prefix.c_str(), message);
}

void MessageLog::add_warning(char const* message) {
    if (std::find(warnings.begin(), warnings.end(), message) != warnings.end()) {
        return;
    }
    warnings.emplace_back(message);
    log_warning(prefix.c_str(), message);
}

void log_error(char const* prefix, char const* message) {
    engine::log_error("%s%s\n", prefix, message);
}

void log_warning(char const* prefix, char const* message) {
    engine::log_warning("%s%s\n", prefix, message);
}

void log_message(engine::LogLevel level, char const* format, char const* text) {
    engine::log_leveled(level, format, text);
}

void log_message(char const* format, std::int32_t value) {
    engine::log_notice(format, value);
}

void log_message(char const* format, std::int32_t index, double value) {
    engine::log_notice(format, index, value);
}
}
