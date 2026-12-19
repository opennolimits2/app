#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/intern/memory_file.hpp"
#include "engine/lightweight_semaphore.hpp"
#include "engine/log_function.hpp"
#include "engine/mutex.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spin_lock.hpp"
#include "engine/system.hpp"
#include "engine/unicode.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/nativemethods/native_methods.hpp"
#include "nolimits/telemetry_client.hpp"
#include "nolimits/telemetry_message.hpp"
#include "nolimits/telemetry_server.hpp"
#include "nolimits/version.hpp"

#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr std::array<std::uint8_t, 4> PROGRAM_VERSION = {
    static_cast<std::uint8_t>(version_code >> 24),
    static_cast<std::uint8_t>(version_code >> 16),
    static_cast<std::uint8_t>(version_code >> 8),
    static_cast<std::uint8_t>(version_code),
};
constexpr std::size_t FLAGS_OFFSET = 0;
constexpr std::size_t SECOND_FLAGS_OFFSET = 1;
constexpr std::size_t UNKNOWN_FLAGS_LIMIT = 2;

struct ReceivedMessages {
    std::vector<TelemetryMessage> items;

    ReceivedMessages() = default;
    ReceivedMessages(ReceivedMessages const&) = delete;
    ReceivedMessages& operator=(ReceivedMessages const&) = delete;

    ~ReceivedMessages() {
        clear();
    }

    void clear() {
        items.clear();
    }
};

void flush_pending_when_present(std::vector<TelemetryMessage*>& pending) {
    if (pending.empty()) {
        return;
    }
    auto& lock = telemetry_send_lock();
    lock.lock();
    auto const session_active = telemetry_play_session_active;
    telemetry_pending_commands = session_active ? &pending : nullptr;
    lock.unlock();
    if (!session_active) {
        process_telemetry_commands(&pending, false);
    } else {
        telemetry_reply_semaphore().wait();
    }
    pending.clear();
}

engine::IntrusivePointer<TelemetryWindowMessage> create_window_message(TelemetryCommand command) {
    return engine::IntrusivePointer<TelemetryWindowMessage>(new TelemetryWindowMessage(command));
}

}

namespace {

void send_simple_window_command(TelemetryCommand command, TelemetryMessage& reply) {
    auto message = create_window_message(command);
    message->deliver(reply);
}

void send_boolean_window_command(TelemetryCommand command, bool boolean_argument, TelemetryMessage& reply) {
    auto message = create_window_message(command);
    message->boolean_argument = boolean_argument;
    message->deliver(reply);
}

void handle_key_states(TelemetryMessage& message) {
    auto const size = message.payload.size();
    if (size == 0) {
        message.set_error("Invalid message");
        return;
    }
    auto const* const bytes = message.payload.data();
    auto const count = bytes[0];
    if (size != 1 + static_cast<std::size_t>(count) * 2) {
        message.set_error("Invalid message");
        return;
    }
    telemetry_request_lock().lock();
    auto& values = telemetry_custom_bool_values;
    for (std::size_t index = 0; index != count; ++index) {
        auto const identifier = bytes[1 + index * 2];
        auto const pressed = bytes[2 + index * 2] != 0;
        auto const released_state = (values[identifier] & 1) == 0;
        if (pressed != released_state) {
            continue;
        }
        values[identifier] = values[identifier] + 1;
    }
    telemetry_request_lock().unlock();
    message.set_success();
}

void handle_custom_values(TelemetryMessage& message) {
    auto const size = message.payload.size();
    if (size == 0) {
        message.set_error("Invalid message");
        return;
    }
    auto const* const bytes = message.payload.data();
    auto const count = bytes[0];
    if (size != 1 + static_cast<std::size_t>(count) * 5) {
        message.set_error("Invalid message");
        return;
    }
    telemetry_request_lock().lock();
    auto& values = telemetry_custom_float_values;
    for (std::size_t index = 0; index != count; ++index) {
        auto const identifier = bytes[1 + index * 5];
        values[identifier] = std::bit_cast<float>(read_big_endian(bytes + 2 + index * 5));
    }
    telemetry_request_lock().unlock();
    message.set_success();
}

void handle_load_park(TelemetryMessage& message, std::vector<TelemetryMessage*>& pending) {
    auto const size = message.payload.size();
    if (size < 2) {
        message.set_error("Invalid message");
        return;
    }
    auto const flags = message.payload[FLAGS_OFFSET];
    if (flags >= UNKNOWN_FLAGS_LIMIT) {
        message.set_error("Unknown flags parameter");
        return;
    }
    std::string text;
    for (std::size_t index = SECOND_FLAGS_OFFSET; index != size; ++index) {
        auto const character = message.payload[index];
        if (character == 0) {
            message.set_error("Invalid UTF8 string");
            return;
        }
        text.push_back(static_cast<char>(character));
    }
    if (!engine::is_valid_utf8(text.c_str())) {
        message.set_error("Invalid UTF8 string");
        return;
    }
    engine::FilePath path;
    path.set_text(text.c_str());
    if (path.text.empty()) {
        message.set_error("invalid file path");
        return;
    }
    if (path.text.front() != '/' && path.protocol_separator() == -1) {
        if (!path.prepend_path(engine::application_directory())) {
            message.set_error("invalid file path");
            return;
        }
    }
    if (!engine::File::path_exists(path)) {
        message.set_error("invalid file path");
        return;
    }
    flush_pending_when_present(pending);
    engine::log_notice("Telemetry: Loading Park Requested: %s\n", path.text.c_str());
    auto window_message = create_window_message(TelemetryCommand::open_park);
    window_message->path.swap(path);
    window_message->boolean_argument = flags != 0;
    window_message->deliver(message);
}

void handle_select_seat(TelemetryMessage& message, std::vector<TelemetryMessage*>& pending) {
    if (message.payload.size() != 0x10) {
        message.set_error("Invalid message");
        return;
    }
    flush_pending_when_present(pending);
    engine::intern::MemoryFile payload(engine::FilePath(), 0, &message.payload, true);
    payload.open_for_reading();
    auto window_message = create_window_message(TelemetryCommand::select_ride);
    for (auto& index : window_message->seat) {
        std::uint32_t value = 0;
        payload.read_uint32_big_endian(value);
        index = static_cast<std::int32_t>(value);
    }
    window_message->deliver(message);
}

void handle_place_camera(TelemetryMessage& message, std::vector<TelemetryMessage*>& pending) {
    if (message.payload.size() != 0x15) {
        message.set_error("Invalid message");
        return;
    }
    flush_pending_when_present(pending);
    engine::intern::MemoryFile payload(engine::FilePath(), 0, &message.payload, true);
    payload.open_for_reading();
    auto window_message = create_window_message(TelemetryCommand::place_camera);
    auto& position = window_message->camera_position;
    payload.read_float_big_endian(position.x);
    payload.read_float_big_endian(position.y);
    payload.read_float_big_endian(position.z);
    float yaw = 0.0f;
    float pitch = 0.0f;
    payload.read_float_big_endian(yaw);
    payload.read_float_big_endian(pitch);
    window_message->camera_yaw = engine::radians(yaw);
    window_message->camera_pitch = engine::radians(pitch);
    window_message->camera_walks = payload.read_byte() != 0;
    window_message->deliver(message);
}

void process_received_message(TelemetryMessage& message, std::vector<TelemetryMessage*>& pending) {
    if (message.type > TelemetryMessageType::place_camera) {
        message.set_error("Unknown message");
        return;
    }
    switch (message.type) {
    case TelemetryMessageType::hello:
        if (!message.payload.empty()) {
            message.set_error("Invalid message");
            return;
        }
        message.set_success();
        return;
    case TelemetryMessageType::version_request:
        if (!message.payload.empty()) {
            message.set_error("Invalid message");
            return;
        }
        message.type = TelemetryMessageType::version_reply;
        message.payload.resize(PROGRAM_VERSION.size());
        for (std::size_t index = 0; index != PROGRAM_VERSION.size(); ++index) {
            message.payload[index] = PROGRAM_VERSION[index];
        }
        return;
    case TelemetryMessageType::set_key_states:
        handle_key_states(message);
        return;
    case TelemetryMessageType::set_custom_values:
        handle_custom_values(message);
        return;
    case TelemetryMessageType::load_park:
        handle_load_park(message, pending);
        return;
    case TelemetryMessageType::close_park:
        if (!message.payload.empty()) {
            message.set_error("Invalid message");
            return;
        }
        flush_pending_when_present(pending);
        engine::log_notice("Telemetry: Closing Park Requested\n");
        send_simple_window_command(TelemetryCommand::close_park, message);
        return;
    case TelemetryMessageType::quit_server:
        if (!message.payload.empty()) {
            message.set_error("Invalid message");
            return;
        }
        flush_pending_when_present(pending);
        engine::log_notice("Telemetry: Quit Server Requested\n");
        send_simple_window_command(TelemetryCommand::quit, message);
        return;
    case TelemetryMessageType::set_pause:
        if (message.payload.size() != 1) {
            message.set_error("Invalid message");
            return;
        }
        flush_pending_when_present(pending);
        send_boolean_window_command(TelemetryCommand::set_paused, message.payload[FLAGS_OFFSET] != 0, message);
        return;
    case TelemetryMessageType::reset_park: {
        if (message.payload.size() != 1) {
            message.set_error("Invalid message");
            return;
        }
        flush_pending_when_present(pending);
        auto const paused = message.payload[FLAGS_OFFSET] != 0;
        engine::log_notice("Telemetry: Reset Park (%d) Requested\n", static_cast<std::uint64_t>(paused));
        send_boolean_window_command(TelemetryCommand::reenter_play, paused, message);
        return;
    }
    case TelemetryMessageType::select_seat:
        handle_select_seat(message, pending);
        return;
    case TelemetryMessageType::set_attraction_mode:
        if (message.payload.size() != 1) {
            message.set_error("Invalid message");
            return;
        }
        flush_pending_when_present(pending);
        send_boolean_window_command(TelemetryCommand::set_attraction_mode, message.payload[FLAGS_OFFSET] != 0, message);
        return;
    case TelemetryMessageType::recenter_vr:
        if (!message.payload.empty()) {
            message.set_error("Invalid message");
            return;
        }
        flush_pending_when_present(pending);
        send_simple_window_command(TelemetryCommand::reset_head_mounted_view, message);
        return;
    case TelemetryMessageType::place_camera:
        handle_place_camera(message, pending);
        return;
    case TelemetryMessageType::success_reply:
    case TelemetryMessageType::error_reply:
    case TelemetryMessageType::version_reply:
    case TelemetryMessageType::status_reply:
    case TelemetryMessageType::coaster_count_reply:
    case TelemetryMessageType::text_reply:
    case TelemetryMessageType::ride_station_reply:
    case TelemetryMessageType::station_flags_reply:
        message.set_error("Unexpected message");
        return;
    default:
        pending.push_back(&message);
        return;
    }
}

void send_replies(ReceivedMessages& received) {
    telemetry_clients_mutex().lock();
    auto& clients = telemetry_clients();
    for (auto const& client : clients) {
        if (received.items.empty()) {
            continue;
        }
        auto locked = false;
        for (auto const& message : received.items) {
            if (message.client_id != client->id) {
                continue;
            }
            if (!locked) {
                client->message_mutex.lock();
            }
            client->append_reply_frame(message);
            locked = true;
        }
        if (locked) {
            client->reply_semaphore.post();
            client->message_mutex.unlock();
        }
    }
    telemetry_clients_mutex().unlock();
}
}

void telemetry_command_loop() {
    ReceivedMessages received;
    std::vector<TelemetryMessage*> pending;
    while (telemetry_command_running().load(std::memory_order_acquire)) {
        engine::System::sleep(5);
        telemetry_clients_mutex().lock();
        for (auto const& client : telemetry_clients()) {
            client->message_mutex.lock();
            auto& incoming = client->incoming_messages;
            if (!incoming.empty()) {
                for (auto const& source : incoming) {
                    received.items.emplace_back();
                    auto& copy = received.items.back();
                    copy.type = source.type;
                    copy.request_identifier = source.request_identifier;
                    copy.payload = source.payload;
                    copy.client_id = client->id;
                }
                incoming.clear();
            }
            client->message_mutex.unlock();
        }
        telemetry_clients_mutex().unlock();
        if (received.items.empty()) {
            continue;
        }
        pending.clear();
        for (auto& message : received.items) {
            process_received_message(message, pending);
        }
        flush_pending_when_present(pending);
        send_replies(received);
        received.clear();
    }
}
}
