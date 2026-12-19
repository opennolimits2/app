#pragma once

#include "engine/mutex.hpp"
#include "engine/semaphore.hpp"
#include "engine/socket.hpp"
#include "engine/thread.hpp"
#include "nolimits/telemetry_message.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {

struct TelemetryClient : engine::Runnable {
    TelemetryClient(engine::Socket accepted, std::uint32_t client_id);
    ~TelemetryClient() override;
    void run() override;

    engine::Socket socket;
    std::uint32_t id = 0;
    engine::Mutex mutex;
    engine::Mutex message_mutex;
    engine::Semaphore reply_semaphore;
    std::vector<std::uint8_t> receive_buffer;
    std::vector<std::uint8_t> send_buffer;
    std::vector<TelemetryMessage> incoming_messages;
    std::atomic<bool> running{false};
    bool finished = false;
    bool socket_open = false;
    std::unique_ptr<engine::Thread> thread;

    void stop(bool wake_reply_waiter);
    void report_receive_failure(std::int64_t received) const;
    void report_send_failure() const;
    void parse_frames();
    void append_reply_frame(TelemetryMessage const& message);
};

inline std::uint32_t read_big_endian(std::uint8_t const* bytes) {
    return (static_cast<std::uint32_t>(bytes[0]) << 24) | (static_cast<std::uint32_t>(bytes[1]) << 16) | (static_cast<std::uint32_t>(bytes[2]) << 8) |
           bytes[3];
}

}
