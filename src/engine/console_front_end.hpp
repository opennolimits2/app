#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/log_function.hpp"
#include "engine/messages/message_handler.hpp"
#include "engine/mutex.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

namespace engine {
struct SpinLock;

struct ConsoleFrontEnd : messages::MessageHandler {
};

struct Console;

enum class ConsoleMessageType : std::int32_t {
    printed_text = 0,
};

struct ConsoleMessage {
    ConsoleMessageType type = ConsoleMessageType::printed_text;
    LogLevel level = LogLevel::discarded;
    Console* console = nullptr;
};

enum class NativeConsoleCommandType : std::uint8_t {
    wake_up = 0,
    line = 1,
};

struct NativeConsoleCommand {
    std::string text;
    NativeConsoleCommandType type = NativeConsoleCommandType::wake_up;
    LogLevel level = LogLevel::discarded;

    void post();

private:
    bool merge_into(std::vector<NativeConsoleCommand>& pending) const;
};

struct ConsoleLine;

std::vector<IntrusivePointer<ConsoleFrontEnd>>& console_front_ends();
Mutex& console_mutex();
IntrusivePointer<ConsoleFrontEnd>& native_console();
IntrusivePointer<ConsoleFrontEnd> create_native_console(Console* console, char const* title, bool show);

bool is_main_thread();

void process_native_console_commands();

void add_console_front_end(ConsoleFrontEnd* front_end);
void remove_console_front_end(ConsoleFrontEnd* front_end);
void abandon_console_front_ends();
void open_native_console(char const* title, bool show);

std::thread::id& main_thread_handle();
SpinLock& console_message_lock();
std::array<std::vector<NativeConsoleCommand>, 2>& console_messages();

}
