#include "engine/console_front_end.hpp"

#include "engine/console.hpp"
#include "engine/native_console_front_end.hpp"
#include "engine/renderer.hpp"
#include "engine/spin_lock.hpp"

#include <array>
#include <atomic>
#include <cstdint>
#include <thread>
#include <utility>
#include <vector>

namespace engine {

namespace {

std::uint8_t console_printing = 0;

void append_front_end(ConsoleFrontEnd* front_end) {
    console_mutex().lock();
    console_front_ends().push_back(IntrusivePointer<ConsoleFrontEnd>::retained(front_end));
    console_mutex().unlock();
}

}

void add_console_front_end(ConsoleFrontEnd* front_end) {
    append_front_end(front_end);
}

void remove_console_front_end(ConsoleFrontEnd* front_end) {
    console_mutex().lock();
    auto& front_ends = console_front_ends();
    auto position = front_ends.begin();
    while (position != front_ends.end() && position->get() != front_end) {
        ++position;
    }
    if (position == front_ends.end()) {
        console_mutex().unlock();
        return;
    }
    for (auto next = position + 1; next != front_ends.end(); ++next) {
        std::swap(*position, *next);
        ++position;
    }
    while (front_ends.end() != position) {
        front_ends.pop_back();
    }
    console_mutex().unlock();
}

void abandon_console_front_ends() {
    native_console().release_ownership();
    auto& front_ends = console_front_ends();
    for (auto& front_end : front_ends) {
        front_end.release_ownership();
    }
    front_ends.clear();
}

void open_native_console(char const* title, bool show) {
    auto& console = native_console();
    if (console.get() != nullptr) {
        return;
    }
    auto created = create_native_console(console_instance.get(), title, show);
    std::swap(console, created);
    created.reset();
    if (console.get() == nullptr) {
        return;
    }
    append_front_end(console.get());
}

bool is_main_thread() {
    return std::this_thread::get_id() == main_thread_handle();
}

void process_native_console_commands() {
    auto& printing = console_printing;
    if ((printing & 1) != 0) {
        return;
    }
    printing = 1;
    auto& lock = console_message_lock();
    lock.lock();
    auto& [pending, processing] = console_messages();
    if (pending.empty()) {
        lock.unlock();
        printing = 0;
        return;
    }
    pending.swap(processing);
    lock.unlock();
    for (auto const& command : processing) {
        if (command.type == NativeConsoleCommandType::line) {
            if (auto* const console = native_console().get(); console != nullptr) {
                static_cast<NativeConsoleFrontEnd*>(console)->print_line(command.level, command.text);
            }
            continue;
        }
        if (command.type != NativeConsoleCommandType::wake_up || Renderer::instance() == nullptr) {
            continue;
        }
        std::int32_t expected = 0;
        std::atomic_ref{engine::Renderer::pending_frames}.compare_exchange_strong(expected, 1, std::memory_order_relaxed);
    }
    processing.clear();
    printing = 0;
}

std::vector<IntrusivePointer<ConsoleFrontEnd>>& console_front_ends() {
    static std::vector<IntrusivePointer<ConsoleFrontEnd>> front_ends;
    return front_ends;
}

std::thread::id& main_thread_handle() {
    static std::thread::id handle;
    return handle;
}

Mutex& console_mutex() {
    static Mutex mutex;
    return mutex;
}

IntrusivePointer<ConsoleFrontEnd>& native_console() {
    static IntrusivePointer<ConsoleFrontEnd> console;
    return console;
}

SpinLock& console_message_lock() {
    static SpinLock lock;
    return lock;
}

std::array<std::vector<NativeConsoleCommand>, 2>& console_messages() {
    static std::array<std::vector<NativeConsoleCommand>, 2> messages;
    return messages;
}

}
