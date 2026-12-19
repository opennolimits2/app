#include "engine/collada_timer.hpp"

#include "engine/log_function.hpp"
#include "engine/system.hpp"

#include <cstdint>

namespace engine {
ColladaTimer::ColladaTimer(char const* timer_name, std::int32_t start, LogLevel timer_level) {
    name.append(timer_name);
    level = timer_level;
    if (start != 0) {
        running = true;
        start_milliseconds = static_cast<std::int32_t>(System::milliseconds());
    }
}

ColladaTimer::~ColladaTimer() {
    if (running) {
        auto const elapsed = static_cast<std::int32_t>(System::milliseconds()) - start_milliseconds;
        running = false;
        char const* text = nullptr;
        if (name.length != 0) {
            text = name.text;
        }
        if (text == nullptr) {
            text = "Time needed";
        }
        log_leveled(level, "%s: %dms\n", text, elapsed);
    }
}

void ColladaTimer::start(ColladaTimer* timer) {
    timer->running = true;
    timer->start_milliseconds = static_cast<std::int32_t>(System::milliseconds());
}

std::int32_t ColladaTimer::finish(ColladaTimer* timer, char const* text) {
    if (!timer->running) {
        return 0;
    }
    auto const elapsed = static_cast<std::int32_t>(System::milliseconds()) - timer->start_milliseconds;
    timer->running = false;
    if (text == nullptr && timer->name.length != 0) {
        text = timer->name.text;
    }
    if (text == nullptr) {
        text = "Time needed";
    }
    log_leveled(timer->level, "%s: %dms\n", text, elapsed);
    return elapsed;
}
}
