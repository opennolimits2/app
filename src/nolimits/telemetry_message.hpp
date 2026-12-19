#pragma once


#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {

struct NLCoaster;
struct Play;
struct StationStateMachine;
enum class TelemetryResult;

enum class TelemetryMessageType {
    hello = 0,
    success_reply = 1,
    error_reply = 2,
    version_request = 3,
    version_reply = 4,
    status_request = 5,
    status_reply = 6,
    coaster_count_request = 7,
    coaster_count_reply = 8,
    coaster_name_request = 9,
    text_reply = 10,
    ride_station_request = 11,
    ride_station_reply = 12,
    emergency_stop_request = 13,
    station_flags_request = 14,
    station_flags_reply = 15,
    station_dispatch_mode_request = 16,
    station_dispatch_request = 17,
    station_gates_request = 18,
    station_harness_request = 19,
    station_platform_request = 20,
    station_flyer_cars_request = 21,
    set_key_states = 22,
    set_custom_values = 23,
    load_park = 24,
    close_park = 25,
    quit_server = 26,
    set_pause = 27,
    reset_park = 28,
    select_seat = 29,
    set_attraction_mode = 30,
    recenter_vr = 31,
    place_camera = 32,
};

struct TelemetryMessage {
    TelemetryMessageType type = TelemetryMessageType::hello;
    std::uint32_t request_identifier = 0;
    std::uint32_t client_id = 0;
    std::vector<std::uint8_t> payload;

    void set_error(char const* text);
    void set_text(std::string const& text);
    void set_success();
    void set_result(TelemetryResult result);
    void set_status(Play* play);
    void set_ride_station(Play* play);
    void set_station_flags(NLCoaster const* coaster, StationStateMachine const* machine, Play* play);
    void push_big_endian(std::uint32_t value);
    void assign_payload(char const* text, std::size_t length);
};

enum class TelemetryCommand {
    open_park,
    close_park,
    quit,
    set_paused,
    set_attraction_mode,
    reenter_play,
    select_ride,
    reset_head_mounted_view,
    place_camera,
};

enum class TelemetryResult {
    handled = 0,
    unknown_command = 1,
    license_required = 2,
    busy = 3,
    no_park = 4,
    not_playing = 5,
    ride_unavailable = 6,
    head_mounted_unavailable = 7,
};

struct TelemetryStatus {
    std::array<std::uint32_t, 19> values{};
};

void process_telemetry_commands(void* commands, bool final_pass);

}
