#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/lightweight_semaphore.hpp"
#include "engine/mutex.hpp"
#include "engine/socket.hpp"
#include "engine/spin_lock.hpp"
#include "engine/thread.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct TelemetryClient;

inline bool telemetry_socket_library_active = false;
inline bool telemetry_server_running = false;
std::atomic<bool>& telemetry_accept_running();
std::atomic<bool>& telemetry_command_running();
void stop_telemetry_accept_thread();
void telemetry_command_loop();
void telemetry_accept_loop();

inline std::unique_ptr<engine::Thread> telemetry_accept_thread;
inline std::unique_ptr<engine::Thread> telemetry_command_thread;
engine::Socket& telemetry_listen_socket();
std::vector<engine::IntrusivePointer<TelemetryClient>>& telemetry_clients();
engine::Mutex& telemetry_clients_mutex();
engine::SpinLock& telemetry_send_lock();
engine::LightweightSemaphore& telemetry_reply_semaphore();
engine::SpinLock& telemetry_request_lock();
inline bool telemetry_play_session_active = false;
inline void* telemetry_pending_commands = nullptr;

}
