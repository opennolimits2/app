#include "nolimits/telemetry_message.hpp"

#include "engine/allege.hpp"
#include "engine/flags.hpp"
#include "engine/quaternion.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/park.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/section.hpp"
#include "nolimits/station.hpp"
#include "nolimits/telemetry_client.hpp"
#include "nolimits/train.hpp"

#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
enum class TelemetryStatusFlag {
    running = 1u << 0,
    ride_view_valid = 1u << 1,
    paused = 1u << 2,
    head_mounted_user_present = 1u << 3,
};

enum class TelemetryRideViewMode {
    none = 0,
    ride_view = 1,
    external_ride_view = 2,
};

enum class TelemetryStationFlag {
    emergency_stop = 1u << 0,
    manual_dispatch = 1u << 1,
    dispatch_enabled = 1u << 2,
    gates_close_enabled = 1u << 3,
    gates_open_enabled = 1u << 4,
    harness_close_enabled = 1u << 5,
    harness_open_enabled = 1u << 6,
    platform_engage_enabled = 1u << 7,
    platform_disengage_enabled = 1u << 8,
    flyer_car_lock_enabled = 1u << 9,
    flyer_car_unlock_enabled = 1u << 10,
    train_waiting = 1u << 11,
    waiting_train_selected = 1u << 12,
};
}
}

template <>
inline constexpr bool is_flag_enum<nolimits::TelemetryStatusFlag> = true;

template <>
inline constexpr bool is_flag_enum<nolimits::TelemetryStationFlag> = true;

namespace nolimits {
void Play::fill_telemetry_status(TelemetryStatus* status) {
    if (running == 0) {
        return;
    }
    status->values[0] |= static_cast<std::uint32_t>(TelemetryStatusFlag::running);
    if (paused != 0) {
        status->values[0] |= static_cast<std::uint32_t>(TelemetryStatusFlag::running | TelemetryStatusFlag::paused);
    }
    status->values[1] = update_counter;
    if (play_views_instance() == nullptr) {
        return;
    }
    if (play_views_instance()->is_ride_view()) {
        status->values[2] = static_cast<std::uint32_t>(TelemetryRideViewMode::ride_view);
    } else if (play_views_instance()->is_external_ride_view()) {
        status->values[2] = static_cast<std::uint32_t>(TelemetryRideViewMode::external_ride_view);
    } else {
        status->values[2] = static_cast<std::uint32_t>(TelemetryRideViewMode::none);
    }
    if (current_ride_index < 0) {
        return;
    }
    auto* const ride = current_ride();
    if (ride == nullptr) {
        return;
    }
    if (ride->valid && play_views_instance()->is_ride_view()) {
        status->values[0] |= static_cast<std::uint32_t>(TelemetryStatusFlag::ride_view_valid);
    }
    auto const* const coaster = ride->coaster.get();
    if (coaster == nullptr) {
        return;
    }
    status->values[3] = static_cast<std::uint32_t>(park->coaster_index(coaster));
    if (coaster->style != nullptr) {
        status->values[4] = static_cast<std::uint32_t>(coaster->style->style_id);
    }
    status->values[5] = static_cast<std::uint32_t>(ride->train_index);
    status->values[6] = static_cast<std::uint32_t>(ride->car_index);
    status->values[7] = static_cast<std::uint32_t>(ride->seat_index);
    double velocity = 0;
    if (ride->train_velocity(&velocity)) {
        status->values[8] = std::bit_cast<std::uint32_t>(static_cast<float>(velocity));
    }
    engine::Vector3<float> position;
    engine::Quaternion<float> orientation;
    if (ride->camera_pose(&position, &orientation)) {
        status->values[9] = std::bit_cast<std::uint32_t>(position.x);
        status->values[10] = std::bit_cast<std::uint32_t>(position.y);
        status->values[11] = std::bit_cast<std::uint32_t>(position.z);
        status->values[12] = std::bit_cast<std::uint32_t>(orientation.x);
        status->values[13] = std::bit_cast<std::uint32_t>(orientation.y);
        status->values[14] = std::bit_cast<std::uint32_t>(orientation.z);
        status->values[15] = std::bit_cast<std::uint32_t>(orientation.w);
    }
    engine::Vector4<double> force;
    if (!ride->g_force(force)) {
        return;
    }
    status->values[16] = std::bit_cast<std::uint32_t>(static_cast<float>(force.x));
    status->values[17] = std::bit_cast<std::uint32_t>(static_cast<float>(force.y));
    status->values[18] = std::bit_cast<std::uint32_t>(static_cast<float>(force.z));
}

namespace {
constexpr std::size_t STATUS_PAYLOAD_CAPACITY = 0x4c;

struct StationControlFlag {
    StationControlQuery query;
    TelemetryStationFlag telemetry_flag;
};

constexpr std::array STATION_CONTROL_FLAGS = {
    StationControlFlag{StationControlQuery::gates_close_enabled, TelemetryStationFlag::gates_close_enabled},
    StationControlFlag{StationControlQuery::gates_open_enabled, TelemetryStationFlag::gates_open_enabled},
    StationControlFlag{StationControlQuery::harness_close_enabled, TelemetryStationFlag::harness_close_enabled},
    StationControlFlag{StationControlQuery::harness_open_enabled, TelemetryStationFlag::harness_open_enabled},
    StationControlFlag{StationControlQuery::platform_engage_enabled, TelemetryStationFlag::platform_engage_enabled},
    StationControlFlag{StationControlQuery::platform_disengage_enabled, TelemetryStationFlag::platform_disengage_enabled},
    StationControlFlag{StationControlQuery::flyer_car_lock_enabled, TelemetryStationFlag::flyer_car_lock_enabled},
    StationControlFlag{StationControlQuery::flyer_car_unlock_enabled, TelemetryStationFlag::flyer_car_unlock_enabled},
};

std::size_t payload_size(TelemetryMessage const* message) {
    return message->payload.size() & 0xffff;
}

}

namespace {

CoasterStation const* find_station(NLCoaster const* coaster, std::uint32_t index) {
    auto const& stations = coaster->stations;
    auto const count = stations.size();
    if (static_cast<std::int32_t>(index) >= static_cast<std::int32_t>(count)) {
        return nullptr;
    }
    ASSERT_VECTOR_INDEX(index, count);
    return &stations[index];
}

}

void TelemetryMessage::set_status(Play* play) {
    TelemetryStatus status;
    status.values[0] = 0;
    status.values[1] = 0;
    status.values[2] = 0;
    for (std::size_t index = 3; index != 8; ++index) {
        status.values[index] = 0xffffffff;
    }
    if (play != nullptr) {
        play->fill_telemetry_status(&status);
    }
    if (head_mounted_user_present.load(std::memory_order_acquire)) {
        status.values[0] |= static_cast<std::uint32_t>(TelemetryStatusFlag::head_mounted_user_present);
    }
    payload.clear();
    payload.reserve(STATUS_PAYLOAD_CAPACITY);
    type = TelemetryMessageType::status_reply;
    for (auto const value : status.values) {
        push_big_endian(value);
    }
}

void TelemetryMessage::set_station_flags(NLCoaster const* coaster, StationStateMachine const* machine, Play* play) {
    auto flags = coaster->emergency_stop ? TelemetryStationFlag::emergency_stop : TelemetryStationFlag{};
    if (!machine->automatic_dispatch) {
        flags |= machine->control_state(StationControlQuery::dispatch_enabled) ? TelemetryStationFlag::manual_dispatch | TelemetryStationFlag::dispatch_enabled
                                                                                : TelemetryStationFlag::manual_dispatch;
        for (auto const& control : STATION_CONTROL_FLAGS) {
            if (machine->control_state(control.query)) {
                flags |= control.telemetry_flag;
            }
        }
    }
    if (machine->train_on_section != nullptr && machine->train_on_section->train->standstill_time > 0.0) {
        flags |= play->is_current_ride_train(machine->train_on_section->train) ? TelemetryStationFlag::train_waiting | TelemetryStationFlag::waiting_train_selected
                                                                               : TelemetryStationFlag::train_waiting;
    }
    type = TelemetryMessageType::station_flags_reply;
    payload.clear();
    push_big_endian(static_cast<std::uint32_t>(flags));
}

void process_telemetry_commands(void* commands, bool final_pass) {
    Play* play = nullptr;
    if (final_pass) {
        if (auto* const instance = Play::instance(); instance != nullptr) {
            if (instance->running && instance->park->ready) {
                play = instance;
            }
        }
    }
    auto const* const messages = static_cast<std::vector<TelemetryMessage*> const*>(commands);
    for (auto* const message : *messages) {
        if (message->type < TelemetryMessageType::status_request || message->type > TelemetryMessageType::station_flyer_cars_request) {
            message->set_error("Unknown message");
            continue;
        }
        auto const size = payload_size(message);
        auto const* const payload = message->payload.data();
        switch (message->type) {
        case TelemetryMessageType::status_request:
            if (size != 0) {
                message->set_error("Invalid message");
                break;
            }
            message->set_status(play);
            break;
        case TelemetryMessageType::coaster_count_request:
            if (size != 0) {
                message->set_error("Invalid message");
                break;
            }
            if (play == nullptr) {
                message->set_error("Not in play mode");
                break;
            }
            message->type = TelemetryMessageType::coaster_count_reply;
            message->payload.clear();
            message->push_big_endian(static_cast<std::uint32_t>(play->park->coasters.size()));
            break;
        case TelemetryMessageType::coaster_name_request: {
            if (size != 4) {
                message->set_error("Invalid message");
                break;
            }
            if (play == nullptr) {
                message->set_error("Not in play mode");
                break;
            }
            auto const index = read_big_endian(payload);
            if (static_cast<std::int32_t>(index) < 0) {
                message->set_error("Invalid index");
                break;
            }
            auto* const coaster = play->find_coaster(index);
            if (coaster == nullptr) {
                message->set_error("Invalid index");
                break;
            }
            message->set_text(coaster->name());
            break;
        }
        case TelemetryMessageType::ride_station_request:
            if (size != 0) {
                message->set_error("Invalid message");
                break;
            }
            if (play == nullptr) {
                message->set_error("Not in play mode");
                break;
            }
            message->set_ride_station(play);
            break;
        case TelemetryMessageType::emergency_stop_request: {
            if (size != 5) {
                message->set_error("Invalid message");
                break;
            }
            if (play == nullptr) {
                message->set_error("Not in play mode");
                break;
            }
            auto const index = read_big_endian(payload);
            if (static_cast<std::int32_t>(index) < 0) {
                message->set_error("Invalid index");
                break;
            }
            auto* const coaster = play->find_coaster(index);
            if (coaster == nullptr) {
                message->set_error("Invalid index");
                break;
            }
            coaster->set_emergency_stop(payload[4] != 0);
            message->set_success();
            break;
        }
        case TelemetryMessageType::station_flags_request:
        case TelemetryMessageType::station_dispatch_mode_request:
        case TelemetryMessageType::station_dispatch_request:
        case TelemetryMessageType::station_gates_request:
        case TelemetryMessageType::station_harness_request:
        case TelemetryMessageType::station_platform_request:
        case TelemetryMessageType::station_flyer_cars_request: {
            auto const expected_size =
                message->type == TelemetryMessageType::station_flags_request || message->type == TelemetryMessageType::station_dispatch_request ? 8 : 9;
            if (size != static_cast<std::size_t>(expected_size)) {
                message->set_error("Invalid message");
                break;
            }
            if (play == nullptr) {
                message->set_error("Not in play mode");
                break;
            }
            auto const coaster_slot = read_big_endian(payload);
            if (static_cast<std::int32_t>(coaster_slot) < 0) {
                message->set_error("Invalid index");
                break;
            }
            auto* const coaster = play->find_coaster(coaster_slot);
            if (coaster == nullptr) {
                message->set_error("Invalid index");
                break;
            }
            auto const station_slot = read_big_endian(payload + 4);
            if (static_cast<std::int32_t>(station_slot) < 0) {
                message->set_error("Invalid index");
                break;
            }
            auto const* const station = find_station(coaster, station_slot);
            if (station == nullptr) {
                message->set_error("Invalid index");
                break;
            }
            auto* const machine = const_cast<StationStateMachine*>(station->state_machine);
            if (message->type == TelemetryMessageType::station_flags_request) {
                message->set_station_flags(coaster, machine, play);
                break;
            }
            auto const request_argument = payload[8];
            StationRequest requested;
            switch (message->type) {
            case TelemetryMessageType::station_dispatch_mode_request:
                requested = request_argument == 0 ? StationRequest::automatic_dispatch : StationRequest::manual_dispatch;
                break;
            case TelemetryMessageType::station_dispatch_request:
                requested = StationRequest::dispatch;
                break;
            case TelemetryMessageType::station_gates_request:
                requested = request_argument == 0 ? StationRequest::close_gates : StationRequest::open_gates;
                break;
            case TelemetryMessageType::station_harness_request:
                requested = request_argument == 0 ? StationRequest::close_harness : StationRequest::open_harness;
                break;
            case TelemetryMessageType::station_platform_request:
                requested = request_argument != 0 ? StationRequest::disengage_platform : StationRequest::engage_platform;
                break;
            default:
                requested = request_argument == 0 ? StationRequest::lock_flyer_car : StationRequest::unlock_flyer_car;
                break;
            }
            machine->apply_request(requested);
            message->set_success();
            break;
        }
        default:
            message->set_error("Unknown message");
            break;
        }
    }
}
}
