#pragma once

#include "engine/log_function.hpp"
#include "engine/system.hpp"

#include <cstdint>
#include <string>

namespace nolimits {

struct LoadTimer {
    std::string name;
    std::int32_t start = 0;
    engine::LogLevel level = engine::LogLevel::discarded;
    bool running = false;

    LoadTimer(char const* text, bool start_now, engine::LogLevel log_level) : name(text), level(log_level) {
        if (start_now) {
            running = true;
            start = static_cast<std::int32_t>(engine::System::milliseconds());
        }
    }

    LoadTimer(LoadTimer const&) = delete;
    LoadTimer& operator=(LoadTimer const&) = delete;

    std::int32_t stop(char const* text) {
        if (!running) {
            return 0;
        }
        auto const elapsed = static_cast<std::int32_t>(engine::System::milliseconds()) - start;
        running = false;
        auto const* shown = text != nullptr ? text : name.c_str();
        engine::log_leveled(level, "%s: %dms\n", *shown == 0 ? "Time needed" : shown, elapsed);
        return elapsed;
    }

    ~LoadTimer() {
        if (!running) {
            return;
        }
        auto const elapsed = static_cast<std::int32_t>(engine::System::milliseconds()) - start;
        engine::log_leveled(level, "%s: %dms\n", name.empty() ? "Time needed" : name.c_str(), elapsed);
    }
};

}
