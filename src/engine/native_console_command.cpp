#include "engine/console_front_end.hpp"

#include "engine/renderer.hpp"
#include "engine/spin_lock.hpp"

#include <utility>
#include <vector>

namespace engine {
bool NativeConsoleCommand::merge_into(std::vector<NativeConsoleCommand>& pending) const {
    if (type == NativeConsoleCommandType::wake_up) {
        for (auto const& queued : pending) {
            if (queued.type == NativeConsoleCommandType::wake_up) {
                return true;
            }
        }
        return false;
    }
    if (type != NativeConsoleCommandType::line) {
        return false;
    }
    for (auto queued = pending.rbegin(); queued != pending.rend(); ++queued) {
        if (queued->type != NativeConsoleCommandType::line) {
            continue;
        }
        if (queued->level != level) {
            return false;
        }
        queued->text.append(text.data(), text.size());
        return true;
    }
    return false;
}

void NativeConsoleCommand::post() {
    auto& lock = console_message_lock();
    lock.lock();
    auto& pending = console_messages()[0];
    auto const was_empty = pending.empty();
    if (merge_into(pending)) {
        lock.unlock();
        return;
    }
    pending.push_back(std::move(*this));
    lock.unlock();
    if (is_main_thread()) {
        process_native_console_commands();
        return;
    }
    if (!was_empty) {
        return;
    }
    if (auto* const renderer = Renderer::instance(); renderer != nullptr) {
        renderer->wake_up();
    }
}
}
