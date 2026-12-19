#include "engine/lightweight_semaphore.hpp"
#include "engine/spin_lock.hpp"
#include "nolimits/play_frame.hpp"
#include "nolimits/play_lifecycle.hpp"
#include "nolimits/telemetry_message.hpp"
#include "nolimits/telemetry_server.hpp"


namespace nolimits {

void start_telemetry_play_session() {
    if (!telemetry_server_running) {
        return;
    }
    auto& lock = telemetry_send_lock();
    lock.lock();
    telemetry_play_session_active = true;
    lock.unlock();
}

void stop_telemetry_play_session() {
    if (!telemetry_server_running) {
        return;
    }
    auto& lock = telemetry_send_lock();
    lock.lock();
    if (!telemetry_play_session_active) {
        lock.unlock();
        return;
    }
    telemetry_play_session_active = false;
    auto* const commands = telemetry_pending_commands;
    if (commands == nullptr) {
        lock.unlock();
        return;
    }
    telemetry_pending_commands = nullptr;
    lock.unlock();
    process_telemetry_commands(commands, true);
    telemetry_reply_semaphore().post();
}

void flush_telemetry_commands() {
    if (!telemetry_server_running) {
        return;
    }
    auto& lock = telemetry_send_lock();
    lock.lock();
    if (!telemetry_play_session_active) {
        lock.unlock();
        return;
    }
    auto* const commands = telemetry_pending_commands;
    if (commands == nullptr) {
        lock.unlock();
        return;
    }
    telemetry_pending_commands = nullptr;
    lock.unlock();
    process_telemetry_commands(commands, true);
    telemetry_reply_semaphore().post();
}

}
