#pragma once

#include "engine/lightwave/lightwave_object_loader.hpp"
#include "engine/log_function.hpp"
#include "engine/model_loader.hpp"
#include "engine/temp_c_string.hpp"

#include <cstdint>

namespace engine {
struct ColladaTimer {
    ColladaTimer(char const* timer_name, std::int32_t start, LogLevel timer_level);
    ColladaTimer(ColladaTimer const&) = delete;
    ColladaTimer& operator=(ColladaTimer const&) = delete;
    ~ColladaTimer();

    std::int32_t start_milliseconds = 0;
    TempCString<128> name;
    LogLevel level = LogLevel::discarded;
    bool running = false;

    static void start(ColladaTimer* timer);
    static std::int32_t finish(ColladaTimer* timer, char const* text);
};
}
