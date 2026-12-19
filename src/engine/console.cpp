#include "engine/console.hpp"

#include "engine/console_front_end.hpp"
#include "engine/file_path.hpp"
#include "engine/log_function.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace engine {

Console::Console(std::int32_t line_capacity) : capacity(line_capacity), last_line(-1) {
    log_level = LogLevel::notice;
}

void Console::print_text() {
    if (pending_text.empty()) {
        return;
    }
    timestamp = static_cast<std::uint32_t>(System::milliseconds());
    if (!is_log_file_only(log_level)) {
        store_pending_line();
    }
    ConsoleMessage const message = {.type = ConsoleMessageType::printed_text, .level = log_level, .console = this};
    auto const held_console = IntrusivePointer<Console>::retained(this);
    auto& mutex = console_mutex();
    mutex.lock();
    try {
        for (auto const& front_end : console_front_ends()) {
            front_end->handle_message(&message);
        }
    } catch (...) {
        mutex.unlock();
        throw;
    }
    mutex.unlock();
}

ConsoleLine const* Console::line_at(std::int32_t index) const {
    auto const count = lines.size();
    auto const position = index + last_line + 1;
    auto const wrapped = static_cast<std::int32_t>(static_cast<std::size_t>(static_cast<std::int64_t>(position)) % count);
    return lines.data() + wrapped;
}

Console::~Console() = default;

void Console::clear() {
    last_line = -1;
    lines.clear();
}

void Console::store_pending_line() {
    auto const next_line = last_line + 1;
    last_line = next_line == capacity ? 0 : next_line;
    if (static_cast<std::int64_t>(last_line) == static_cast<std::int64_t>(lines.size())) {
        append_empty_line();
    }
    auto& line = lines[static_cast<std::size_t>(last_line)];
    line.text = pending_text;
    line.level = log_level;
    line.timestamp = timestamp;
}

void Console::append_empty_line() {
    lines.emplace_back();
}

std::uint32_t console_level_color(LogLevel level, bool light_text) {
    switch (level) {
    case LogLevel::verbose:
        return light_text ? 0xff00ff00u : 0xff009900u;
    case LogLevel::warning:
        return light_text ? 0xff008affu : 0xff0080ffu;
    case LogLevel::error:
        return light_text ? 0xff4646ffu : 0xff0000ffu;
    default:
        return light_text ? 0xffd7d7d7u : 0xff000000u;
    }
}

bool Console::has_fatal_messages() const {
    for (auto const& line : lines) {
        if (line.level == engine::LogLevel::error) {
            return true;
        }
    }
    return false;
}

bool Console::has_error_messages() const {
    for (auto const& line : lines) {
        if (line.level == engine::LogLevel::warning) {
            return true;
        }
    }
    return false;
}
}
