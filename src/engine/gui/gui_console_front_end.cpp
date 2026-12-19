#include "engine/gui/gui_console_front_end.hpp"

#include "engine/console.hpp"
#include "engine/gui/gui_console_window.hpp"
#include "engine/log_function.hpp"

namespace engine::gui {
GuiConsoleFrontEnd::GuiConsoleFrontEnd() = default;

GuiConsoleFrontEnd::~GuiConsoleFrontEnd() = default;

void GuiConsoleFrontEnd::set_window(GuiConsoleWindow* target) {
    mutex.lock();
    window = target;
    mutex.unlock();
}

void GuiConsoleFrontEnd::handle_message(ConsoleMessage const* message) {
    if (message->type != ConsoleMessageType::printed_text || is_log_file_only(message->level)) {
        return;
    }
    auto* const console = message->console;
    mutex.lock();
    if (window != nullptr) {
        window->console_changed(console);
    }
    mutex.unlock();
}
}
