#pragma once

#include "engine/console.hpp"
#include "engine/mutex.hpp"
#include "engine/native_console_front_end.hpp"
#include "engine/sdl/native_console_window_controller.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace engine::sdl {

struct SDLNativeConsoleFrontEnd : NativeConsoleFrontEnd {
    SDLNativeConsoleFrontEnd(Console* console, bool visible);
    ~SDLNativeConsoleFrontEnd() override;
    void show() override;
    void close() override;
    void print_line(LogLevel level, std::string const& text) override;

    Mutex mutex;
    std::unique_ptr<NativeConsoleWindowController> window_controller;

    static bool process_event(SDL_Event const& event);
    static IntrusivePointer<SDLNativeConsoleFrontEnd>& instance();

private:
    static std::optional<std::u16string> make_string(char const* text, std::size_t length);
};

}
