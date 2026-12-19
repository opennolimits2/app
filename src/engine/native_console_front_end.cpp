#include "engine/native_console_front_end.hpp"

#include "engine/console.hpp"
#include "engine/console_front_end.hpp"
#include "engine/renderer.hpp"

#include <cstdint>
#include <vector>

namespace engine {
NativeConsoleFrontEnd::NativeConsoleFrontEnd(Console* attached) : console(IntrusivePointer<Console>::retained(attached)) {}

NativeConsoleFrontEnd::~NativeConsoleFrontEnd() = default;

void NativeConsoleFrontEnd::handle_message(ConsoleMessage const* message) {
    if (message->type != ConsoleMessageType::printed_text || is_log_file_only(message->level)) {
        return;
    }
    auto* const source = message->console;
    if (source != console.get()) {
        return;
    }
    auto const line_count = static_cast<std::int32_t>(source->lines.size());
    if (line_count < 1) {
        return;
    }
    auto const* const line = source->line_at(line_count - 1);
    if (is_log_file_only(line->level)) {
        return;
    }
    if (is_main_thread()) {
        print_line(line->level, line->text);
        return;
    }
    NativeConsoleCommand command;
    command.type = NativeConsoleCommandType::line;
    command.level = line->level;
    command.text = line->text;
    command.post();
}
}
