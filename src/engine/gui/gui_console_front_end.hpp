#pragma once

#include "engine/console_front_end.hpp"
#include "engine/mutex.hpp"

namespace engine::gui {
struct GuiConsoleWindow;

struct GuiConsoleFrontEnd : ConsoleFrontEnd {
    GuiConsoleFrontEnd();
    ~GuiConsoleFrontEnd() override;
    void handle_message(ConsoleMessage const* message) override;

    Mutex mutex;
    GuiConsoleWindow* window = nullptr;

    void set_window(GuiConsoleWindow* target);
};
}
