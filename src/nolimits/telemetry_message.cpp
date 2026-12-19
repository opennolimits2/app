#include "nolimits/telemetry_message.hpp"

#include "engine/log_function.hpp"
#include "engine/quaternion.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/park.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/station.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace nolimits {
void TelemetryMessage::assign_payload(char const* text, std::size_t length) {
    auto const size = std::min<std::size_t>(length, UINT16_MAX);
    payload.resize(size);
    for (std::size_t index = 0; index != size; ++index) {
        payload[index] = static_cast<std::uint8_t>(text[index]);
    }
}

void TelemetryMessage::set_error(char const* text) {
    auto const length = std::strlen(text);
    type = TelemetryMessageType::error_reply;
    assign_payload(text, length);
}

void TelemetryMessage::set_text(std::string const& text) {
    type = TelemetryMessageType::text_reply;
    assign_payload(text.c_str(), text.size());
}

void TelemetryMessage::set_success() {
    type = TelemetryMessageType::success_reply;
    payload.clear();
}

void TelemetryMessage::push_big_endian(std::uint32_t value) {
    payload.push_back(static_cast<std::uint8_t>(value >> 24));
    payload.push_back(static_cast<std::uint8_t>(value >> 16));
    payload.push_back(static_cast<std::uint8_t>(value >> 8));
    payload.push_back(static_cast<std::uint8_t>(value));
}

void TelemetryMessage::set_result(TelemetryResult result) {
    if (result > TelemetryResult::head_mounted_unavailable) {
        set_error("Unknown error");
        return;
    }
    switch (result) {
    case TelemetryResult::handled:
        type = TelemetryMessageType::success_reply;
        payload.clear();
        return;
    case TelemetryResult::unknown_command:
        set_error("Unknown message");
        return;
    case TelemetryResult::busy:
        set_error("Application is processing another operation");
        return;
    case TelemetryResult::no_park:
        set_error("No park loaded");
        return;
    case TelemetryResult::not_playing:
        set_error("Not in play mode");
        return;
    case TelemetryResult::ride_unavailable:
        set_error("Invalid index");
        return;
    case TelemetryResult::head_mounted_unavailable:
        set_error("Not in VR mode");
        return;
    default:
        set_error("Unknown error");
        return;
    }
}

void TelemetryMessage::set_ride_station(Play* play) {
    std::uint64_t coaster_slot = static_cast<std::uint64_t>(-1);
    std::uint64_t station_slot = static_cast<std::uint64_t>(-1);
    if (auto* const views = play_views_instance(); views != nullptr) {
        auto* const park = play->park;
        auto* const ride = play->current_ride();
        if (ride != nullptr) {
            auto* const coaster = ride->coaster.get();
            if (coaster != nullptr) {
                coaster_slot = static_cast<std::uint64_t>(park->coaster_index(coaster));
                auto const* const machine = ride->station_state_machine(views->perspective_view.view_state.camera_position, false);
                station_slot = static_cast<std::uint64_t>(coaster->station_index(machine));
            }
        }
    }
    type = TelemetryMessageType::ride_station_reply;
    payload.clear();
    push_big_endian(static_cast<std::uint32_t>(coaster_slot));
    push_big_endian(static_cast<std::uint32_t>(station_slot));
}
}
