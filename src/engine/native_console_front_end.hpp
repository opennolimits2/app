#pragma once

#include "engine/console_front_end.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/log_function.hpp"
#include "engine/mutex.hpp"

#include <string>
#include <thread>

namespace engine {
struct Console;

struct NativeConsoleFrontEnd : ConsoleFrontEnd {
    explicit NativeConsoleFrontEnd(Console* attached);
    ~NativeConsoleFrontEnd() override;
    void handle_message(ConsoleMessage const* message) override;
    virtual void show() = 0;
    virtual void close() = 0;
    virtual void print_line(LogLevel level, std::string const& text) = 0;

    IntrusivePointer<Console> console;
};
}
