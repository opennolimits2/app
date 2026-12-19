#include "nolimits/telemetry_server.hpp"

#include "engine/mutex.hpp"
#include "engine/mutex_scope.hpp"
#include "engine/socket.hpp"
#include "engine/thread.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/telemetry_client.hpp"

#include <atomic>

namespace nolimits {
namespace {

void close_telemetry_listener() {
    auto& listener = telemetry_listen_socket();
    listener.shutdown();
    {
        engine::MutexScope const scope{telemetry_clients_mutex()};
        auto& clients = telemetry_clients();
        for (auto& client : clients) {
            client->stop(true);
            client.reset();
        }
        clients.clear();
    }
    listener.close();
    listener.handle = -1;
}
}

void stop_telemetry_accept_thread() {
    if (telemetry_accept_thread == nullptr) {
        return;
    }
    if (telemetry_accept_running().load(std::memory_order_acquire)) {
        telemetry_accept_running().store(false, std::memory_order_release);
        if (!telemetry_listen_socket().is_invalid()) {
            close_telemetry_listener();
        }
        telemetry_accept_thread->join();
    }
    telemetry_accept_thread.reset();
}

void stop_telemetry_server() {
    telemetry_server_running = false;
    stop_telemetry_accept_thread();
    if (!telemetry_listen_socket().is_invalid()) {
        close_telemetry_listener();
    }
    if (telemetry_command_thread == nullptr) {
        return;
    }
    if (telemetry_command_running().load(std::memory_order_acquire)) {
        telemetry_command_running().store(false, std::memory_order_release);
        telemetry_command_thread->join();
    }
    telemetry_command_thread.reset();
}

void shutdown_telemetry() {
    if (!telemetry_socket_library_active) {
        return;
    }
    engine::release_socket_library();
    telemetry_socket_library_active = false;
}
}
