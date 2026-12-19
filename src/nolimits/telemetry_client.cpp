#include "nolimits/telemetry_client.hpp"

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/log_function.hpp"
#include "engine/mutex.hpp"
#include "engine/mutex_scope.hpp"
#include "engine/ref_object.hpp"
#include "engine/socket.hpp"
#include "engine/thread.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/telemetry_message.hpp"
#include "nolimits/telemetry_server.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t RECEIVE_CHUNK_SIZE = 0x1000;
constexpr std::size_t HEADER_SIZE = 9;
constexpr std::size_t FRAME_OVERHEAD = 10;
constexpr std::size_t MAXIMUM_QUEUED_MESSAGES = 0xfff;

std::uint16_t big_endian_16(std::uint8_t const* bytes) {
    return static_cast<std::uint16_t>((bytes[0] << 8) | bytes[1]);
}

std::uint64_t logged_error(std::int32_t error) {
    return static_cast<std::uint64_t>(static_cast<std::uint32_t>(error));
}

void erase_front(std::vector<std::uint8_t>& buffer, std::size_t count) {
    buffer.erase(buffer.begin(), buffer.begin() + count);
}

void queue_frame(TelemetryClient& client, std::uint8_t const* frame, std::size_t payload_length) {
    auto const type = big_endian_16(frame + 1);
    auto const request_identifier = read_big_endian(frame + 3);
    auto& message = client.incoming_messages.emplace_back();
    message.type = static_cast<TelemetryMessageType>(type);
    message.request_identifier = request_identifier;
    message.payload.resize(payload_length);
    if (payload_length != 0) {
        std::memcpy(message.payload.data(), client.receive_buffer.data() + HEADER_SIZE, payload_length);
    }
}

}

void TelemetryClient::report_receive_failure(std::int64_t received) const {
    if (static_cast<std::int32_t>(received) == 0) {
        engine::log_network("TelemetryServer: Client disconnected.\n");
        return;
    }
    if (socket.error == 0) {
        engine::log_network("TelemetryServer: Client error! Errcode: %d. Disconnecting.\n", received);
        return;
    }
    auto const text = socket.error_text();
    if (text.empty()) {
        engine::log_network("TelemetryServer: Client error! Errorcode=%d. Disconnecting.\n", logged_error(socket.error));
        return;
    }
    engine::log_network("TelemetryServer: Client error! Error: %s (Errorcode=%d). Disconnecting.\n", text.c_str(), logged_error(socket.error));
}

void TelemetryClient::report_send_failure() const {
    if (socket.error == 0) {
        engine::log_network("TelemetryServer: Cannot send data to client! Disconnecting.\n");
        return;
    }
    auto const text = socket.error_text();
    if (text.empty()) {
        engine::log_network("TelemetryServer: Cannot send data to client! Errorcode=%d. Disconnecting.\n", logged_error(socket.error));
        return;
    }
    engine::log_network("TelemetryServer: Cannot send data to client! Error=%s (Errorcode=%d). Disconnecting.\n", text.c_str(),
                      logged_error(socket.error));
}

void TelemetryClient::parse_frames() {
    auto& buffer = receive_buffer;
    while (buffer.size() >= FRAME_OVERHEAD) {
        auto const* const bytes = buffer.data();
        if (bytes[0] != 0x4e) {
            erase_front(buffer, 1);
            continue;
        }
        auto const payload_length = static_cast<std::size_t>(big_endian_16(bytes + 7));
        if (buffer.size() - FRAME_OVERHEAD < payload_length) {
            return;
        }
        if (bytes[HEADER_SIZE + payload_length] != 0x4c) {
            erase_front(buffer, 1);
            continue;
        }
        if (incoming_messages.size() <= MAXIMUM_QUEUED_MESSAGES) {
            queue_frame(*this, bytes, payload_length);
        }
        erase_front(buffer, payload_length + FRAME_OVERHEAD);
    }
}

TelemetryClient::~TelemetryClient() {
    thread.reset();
}

void TelemetryClient::run() {
    std::array<std::uint8_t, RECEIVE_CHUNK_SIZE> chunk;
    while (running.load(std::memory_order_acquire)) {
        auto const received = socket.receive(chunk.data(), RECEIVE_CHUNK_SIZE);
        if (static_cast<std::int32_t>(received) < 1) {
            report_receive_failure(received);
            break;
        }
        auto const received_count = static_cast<std::uint32_t>(received);
        auto const previous_size = receive_buffer.size();
        receive_buffer.resize(previous_size + received_count);
        std::memcpy(receive_buffer.data() + previous_size, chunk.data(), received_count);
        message_mutex.lock();
        auto const messages_before = incoming_messages.size();
        parse_frames();
        auto const messages_after = incoming_messages.size();
        message_mutex.unlock();
        if (messages_after > messages_before) {
            reply_semaphore.wait();
        }
        if (send_buffer.empty()) {
            continue;
        }
        auto const sent = socket.send(send_buffer.data(), static_cast<std::int32_t>(send_buffer.size()));
        send_buffer.clear();
        if (!sent) {
            report_send_failure();
            break;
        }
    }
    mutex.lock();
    if (socket_open) {
        socket.shutdown();
        socket.close();
        socket_open = false;
    }
    mutex.unlock();
    std::atomic_ref<bool>(finished).store(true, std::memory_order_release);
}

void TelemetryClient::append_reply_frame(TelemetryMessage const& message) {
    auto const type = static_cast<std::uint16_t>(message.type);
    auto const request = message.request_identifier;
    auto const size = message.payload.size();
    send_buffer.push_back(0x4e);
    send_buffer.push_back(static_cast<std::uint8_t>(type >> 8));
    send_buffer.push_back(static_cast<std::uint8_t>(type));
    send_buffer.push_back(static_cast<std::uint8_t>(request >> 24));
    send_buffer.push_back(static_cast<std::uint8_t>(request >> 16));
    send_buffer.push_back(static_cast<std::uint8_t>(request >> 8));
    send_buffer.push_back(static_cast<std::uint8_t>(request));
    send_buffer.push_back(static_cast<std::uint8_t>(size >> 8));
    send_buffer.push_back(static_cast<std::uint8_t>(size));
    for (std::size_t index = 0; index != size; ++index) {
        send_buffer.push_back(message.payload[index]);
    }
    send_buffer.push_back(0x4c);
}

TelemetryClient::TelemetryClient(engine::Socket accepted, std::uint32_t client_id) : socket(accepted), id(client_id), reply_semaphore(1, 0) {
    running.store(true, std::memory_order_relaxed);
    socket_open = true;
}

void TelemetryClient::stop(bool wake_reply_waiter) {
    running.store(false, std::memory_order_release);
    if (wake_reply_waiter) {
        reply_semaphore.post();
    }
    {
        engine::MutexScope const scope{mutex};
        if (socket_open) {
            socket.shutdown();
            socket.close();
            socket_open = false;
        }
    }
    if (thread != nullptr) {
        thread->join();
        thread.reset();
    }
    socket.handle = -1;
}
}
