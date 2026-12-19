#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/log_function.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct ConsoleLine {
    std::string text;
    LogLevel level = LogLevel::discarded;
    std::uint32_t timestamp = 0;
};

struct Console : RefObject {
    explicit Console(std::int32_t line_capacity);
    ~Console() override;

    std::int32_t capacity = 0;
    std::int32_t last_line = -1;
    std::vector<ConsoleLine> lines;
    std::string pending_text;
    LogLevel log_level = LogLevel::discarded;
    std::uint32_t timestamp = 0;

    bool has_fatal_messages() const;
    bool has_error_messages() const;
    void print_text();
    void store_pending_line();
    void append_empty_line();
    ConsoleLine const* line_at(std::int32_t index) const;
    void clear();
};

inline IntrusivePointer<Console> console_instance;
std::uint32_t console_level_color(LogLevel level, bool light_text);
}
