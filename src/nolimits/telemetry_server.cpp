#include "nolimits/telemetry_server.hpp"

#include "engine/lightweight_semaphore.hpp"
#include "engine/log_function.hpp"
#include "engine/mutex.hpp"
#include "engine/socket.hpp"
#include "engine/spin_lock.hpp"
#include "engine/thread.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/telemetry_client.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

engine::Socket& telemetry_listen_socket() {
    static engine::Socket listen_socket;
    return listen_socket;
}

std::vector<engine::IntrusivePointer<TelemetryClient>>& telemetry_clients() {
    static std::vector<engine::IntrusivePointer<TelemetryClient>> clients;
    return clients;
}

engine::Mutex& telemetry_clients_mutex() {
    static engine::Mutex mutex;
    return mutex;
}

engine::SpinLock& telemetry_send_lock() {
    static engine::SpinLock lock;
    return lock;
}

engine::LightweightSemaphore& telemetry_reply_semaphore() {
    static engine::LightweightSemaphore semaphore;
    return semaphore;
}

engine::SpinLock& telemetry_request_lock() {
    static engine::SpinLock lock;
    return lock;
}

std::atomic<bool>& telemetry_accept_running() {
    static std::atomic<bool> running = false;
    return running;
}

std::atomic<bool>& telemetry_command_running() {
    static std::atomic<bool> running = false;
    return running;
}

namespace {

std::uint32_t telemetry_client_counter = 0;
constexpr std::size_t MAXIMUM_CLIENT_COUNT = 0x10;
constexpr std::uint32_t FIRST_CLIENT_ID = 1;

bool accept_is_running() {
    return telemetry_accept_running().load(std::memory_order_acquire);
}

void replace_thread(std::unique_ptr<engine::Thread>& slot, void (*function)()) {
    slot = std::make_unique<engine::Thread>(std::function<void()>(function));
    slot->start();
}

}

void initialize_telemetry() {
    telemetry_socket_library_active = engine::acquire_socket_library();
}

bool start_telemetry_server(std::uint16_t port) {
    if (telemetry_server_running) {
        return false;
    }
    std::string error;
    auto const listener = engine::listen_socket(port, error);
    auto& global = telemetry_listen_socket();
    global = listener;
    if (global.is_invalid()) {
        engine::log_warning("TelemetryServer: %s\n", error.c_str());
        stop_telemetry_server();
        return false;
    }
    stop_telemetry_accept_thread();
    telemetry_accept_running().store(true, std::memory_order_release);
    replace_thread(telemetry_accept_thread, &telemetry_accept_loop);
    if (telemetry_command_thread != nullptr) {
        if (telemetry_command_running().load(std::memory_order_acquire)) {
            telemetry_command_running().store(false, std::memory_order_release);
            telemetry_command_thread->join();
        }
        telemetry_command_thread.reset();
    }
    telemetry_command_running().store(true, std::memory_order_release);
    replace_thread(telemetry_command_thread, &telemetry_command_loop);
    telemetry_server_running = true;
    return true;
}

void telemetry_accept_loop() {
    auto& listener = telemetry_listen_socket();
    while (accept_is_running()) {
        if (listener.is_invalid()) {
            break;
        }
        auto connection = listener.accept_connection();
        if (connection.is_invalid()) {
            if (!accept_is_running()) {
                break;
            }
            if (connection.error != 0) {
                engine::log_warning("TelemetryServer: accept failed with error: %d\n", static_cast<std::uint64_t>(connection.error));
            } else {
                engine::log_warning("TelemetryServer: accept failed\n");
            }
            continue;
        }
        telemetry_clients_mutex().lock();
        auto& clients = telemetry_clients();
        for (auto remaining = clients.size(); remaining != 0;) {
            auto const index = remaining - 1;
            if (std::atomic_ref<bool>(clients[index]->finished).load(std::memory_order_acquire)) {
                auto const finished_client = std::move(clients[index]);
                clients.erase(clients.begin() + static_cast<std::ptrdiff_t>(index));
                finished_client->stop(false);
            }
            remaining = index;
        }
        auto const full = clients.size() == MAXIMUM_CLIENT_COUNT;
        if (full || !accept_is_running()) {
            if (!connection.shutdown()) {
                if (connection.error != 0) {
                    engine::log_warning("TelemetryServer: shutdown failed with error: %d\n", static_cast<std::uint64_t>(connection.error));
                } else {
                    engine::log_warning("TelemetryServer: shutdown failed\n");
                }
            }
            connection.close();
            connection.handle = -1;
        } else {
            engine::log_network("TelemetryServer: Client connected\n");
            connection.set_no_delay();
            auto const incremented = telemetry_client_counter + 1;
            auto const client_id = incremented < telemetry_client_counter ? FIRST_CLIENT_ID : incremented;
            telemetry_client_counter = client_id;
            auto* const client = new TelemetryClient(connection, client_id);
            clients.emplace_back(client);
            if (client->thread == nullptr) {
                client->thread = std::make_unique<engine::Thread>(client);
                client->thread->start();
            }
        }
        telemetry_clients_mutex().unlock();
    }
    telemetry_clients_mutex().lock();
    auto& clients = telemetry_clients();
    for (auto& client : clients) {
        client->stop(true);
        client.reset();
    }
    clients.clear();
    telemetry_clients_mutex().unlock();
}

}
