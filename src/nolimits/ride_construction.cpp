#include "nolimits/ride.hpp"

#include "engine/allege.hpp"
#include "engine/text_format.hpp"
#include "nolimits/anti_rollback_device.hpp"
#include "nolimits/block_indicator_control.hpp"
#include "nolimits/block_manual_advance_backward_control.hpp"
#include "nolimits/block_manual_advance_forward_control.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/brake_device.hpp"
#include "nolimits/bwd_off_fwd_switchable_device.hpp"
#include "nolimits/car.hpp"
#include "nolimits/chain_device.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/device.hpp"
#include "nolimits/device_backward_off_forward_control.hpp"
#include "nolimits/device_on_off_control.hpp"
#include "nolimits/external_ride_camera.hpp"
#include "nolimits/lift_device.hpp"
#include "nolimits/main_e_stop_control.hpp"
#include "nolimits/main_operation_mode_control.hpp"
#include "nolimits/main_reset_control.hpp"
#include "nolimits/main_status_control.hpp"
#include "nolimits/ride_control.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/station.hpp"
#include "nolimits/station_automatic_dispatch_ride_control.hpp"
#include "nolimits/station_dispatch_ride_control.hpp"
#include "nolimits/station_flyer_car_ride_control.hpp"
#include "nolimits/station_gates_ride_control.hpp"
#include "nolimits/station_harness_ride_control.hpp"
#include "nolimits/station_platform_device.hpp"
#include "nolimits/station_platform_ride_control.hpp"
#include "nolimits/switch_special_track_control.hpp"
#include "nolimits/track_segmentation.hpp"
#include "nolimits/train.hpp"
#include "nolimits/train_flyer_car_ride_control.hpp"
#include "nolimits/train_harness_ride_control.hpp"
#include "nolimits/train_lash_ride_control.hpp"
#include "nolimits/train_speed_ride_control.hpp"
#include "nolimits/transport_device.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::array SECTION_TYPE_TEXTS = {"Unnamed Station", "Unnamed Lift", "Unnamed Block", "Unnamed Brake", "Unnamed Storage"};
constexpr std::int32_t minimum_special_track_states = 2;

}

struct ControlName {
    std::string name;
    std::int32_t index = 0;
};

namespace {

struct ControlNameReference {
    std::string const* name = nullptr;
    std::int32_t index = 0;
};

struct ControlNameLess {
    bool operator()(ControlNameReference const& left, ControlNameReference const& right) const {
        return *left.name < *right.name;
    }
};

void assign_section_name(std::string& name, NLSection const& section) {
    auto const& section_name = section.section_settings()->name();
    if (section_name.empty()) {
        name.assign("Unnamed");
        return;
    }
    name = section_name;
}

void sort_control_names(std::vector<ControlNameReference>& references) {
    std::ranges::stable_sort(references, ControlNameLess{});
}

}

template <typename Elements>
decltype(auto) Ride::checked_element(Elements const& elements, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, elements.size());
    return elements[index];
}

template <typename Control, typename... Arguments>
void Ride::add_control(Arguments&&... arguments) {
    controls.push_back(std::make_unique<Control>(std::forward<Arguments>(arguments)...));
}

void Ride::add_station_controls(NLCoaster& coaster, BlockNode* node, StationStateMachine const* station) {
    auto* const section = node->section;
    ASSERT(section != nullptr);
    add_control<StationAutomaticDispatchRideControl>(section->section_settings()->name().c_str(), station);
    if (section->platform != nullptr && section->platform->is_required()) {
        add_control<StationPlatformRideControl>(station);
    }
    if (coaster.style->has_flyer_car_ride_control) {
        add_control<StationFlyerCarRideControl>(station);
    }
    add_control<StationHarnessRideControl>(station);
    if (!section->settings.gates_disabled) {
        add_control<StationGatesRideControl>(station);
    }
    add_control<StationDispatchRideControl>(station);
}

void Ride::add_block_station_controls(NLCoaster& coaster) {
    auto const count = static_cast<std::uint32_t>(coaster.block_nodes.size());
    if (static_cast<std::int32_t>(count) < 1) {
        return;
    }
    for (std::uint64_t index = 0; index != count; ++index) {
        auto* const node = checked_element(coaster.block_nodes, index);
        auto const* const station = node->station();
        if (station == nullptr) {
            continue;
        }
        add_station_controls(coaster, node, station);
    }
}

void Ride::add_train_controls(NLCoaster& coaster, std::uint32_t ride_index, std::string& name) {
    auto const train_total = static_cast<std::uint32_t>(coaster.trains.size());
    if (static_cast<std::int32_t>(train_total) < 1) {
        return;
    }
    std::uint32_t train_number = 0;
    for (std::uint64_t train_index = 0; train_index != train_total; ++train_index) {
        auto* const train = checked_element(coaster.trains, train_index).get();
        if (!train->on_track) {
            continue;
        }
        ++train_number;
        engine::format_text(name, "Train %d", static_cast<std::int32_t>(train_number));
        add_control<TrainSpeedRideControl>(name.c_str(), train);
        add_control<TrainLashRideControl>(train);
        add_control<TrainHarnessRideControl>(train);
        if (coaster.style->has_flyer_car_ride_control) {
            add_control<TrainFlyerCarRideControl>(train);
        }
        add_listeners(coaster, train, static_cast<std::int32_t>(train_index), ride_index, name);
    }
}

void Ride::add_device_controls(NLCoaster& coaster, std::string& name) {
    auto const track_total = static_cast<std::uint32_t>(coaster.tracks.size());
    if (static_cast<std::int32_t>(track_total) < 1) {
        return;
    }
    for (std::uint64_t track_index = 0; track_index != track_total; ++track_index) {
        auto& track = checked_element(coaster.tracks, track_index);
        auto const& sections = track.segmentation()->sections;
        auto* const sections_end = sections.data() + sections.size();
        for (auto* position = sections.data(); position != sections_end; ++position) {
            auto* const section = *position;
            auto* const brake = section->brake.get();
            auto* const lift = section->lift.get();
            auto* const transport = section->transport.get();
            if (brake != nullptr) {
                assign_section_name(name, *section);
                name.append(" Brakes");
                add_control<DeviceOnOffControl>(name, &coaster, brake);
            }
            if (lift != nullptr) {
                assign_section_name(name, *section);
                auto has_speed_switch = true;
                if (dynamic_cast<ChainDevice*>(lift->drive.get()) != nullptr) {
                    name.append(" Chain");
                    has_speed_switch = section->anti_rollback == nullptr;
                } else {
                    name.append(" Transports");
                }
                add_control<DeviceBackwardOffForwardControl>(name, &coaster, lift, has_speed_switch);
                continue;
            }
            if (transport != nullptr) {
                assign_section_name(name, *section);
                name.append(" Transports");
                add_control<DeviceBackwardOffForwardControl>(name, &coaster, transport, true);
            }
        }
    }
}

void Ride::add_special_track_controls(NLCoaster& coaster, std::vector<ControlName>& names) {
    auto const count = static_cast<std::uint32_t>(coaster.special_tracks.size());
    if (static_cast<std::int32_t>(count) < 1) {
        return;
    }
    for (std::uint64_t index = 0; index != count; ++index) {
        auto* const special_track = checked_element(coaster.special_tracks, index).get();
        std::string text;
        if (special_track->name().empty()) {
            text.assign("Unnamed Special Track");
        } else {
            text = special_track->name();
        }
        names.push_back(ControlName{.name = text, .index = static_cast<std::int32_t>(index)});
    }
    std::vector<ControlNameReference> references;
    for (auto const& entry : names) {
        references.push_back(ControlNameReference{.name = &entry.name, .index = entry.index});
    }
    sort_control_names(references);
    for (auto const& reference : references) {
        auto* const special_track = checked_element(coaster.special_tracks, static_cast<std::size_t>(reference.index)).get();
        if (special_track->state_count() < minimum_special_track_states) {
            continue;
        }
        add_control<SwitchSpecialTrackControl>(std::string(*reference.name), &coaster, special_track);
    }
}

void Ride::add_block_controls(NLCoaster& coaster, std::vector<ControlName>& names) {
    auto const count = static_cast<std::uint32_t>(coaster.block_nodes.size());
    if (static_cast<std::int32_t>(count) >= 1) {
        for (std::uint64_t index = 0; index != count; ++index) {
            std::string text;
            auto* const node = checked_element(coaster.block_nodes, index);
            auto* const section = node->section;
            auto const& section_name = section->section_settings()->name();
            if (!section_name.empty()) {
                text = section_name;
            } else {
                auto const type_index = static_cast<std::uint32_t>(static_cast<std::uint8_t>(section->settings.type)) - 1;
                text.assign(type_index <= 4 ? SECTION_TYPE_TEXTS[type_index] : "Unnamed Block");
            }
            names.push_back(ControlName{.name = text, .index = static_cast<std::int32_t>(index)});
        }
    }
    for (auto const& entry : names) {
        auto* const node = checked_element(coaster.block_nodes, static_cast<std::size_t>(entry.index));
        if (node->supports_manual_advance_forward()) {
            add_control<BlockManualAdvanceForwardControl>(node);
        }
        if (node->supports_manual_advance_backward()) {
            add_control<BlockManualAdvanceBackwardControl>(node);
        }
        add_control<BlockIndicatorControl>(entry.name.c_str(), node);
    }
}

Ride::Ride(NLCoaster* owning_coaster, std::uint32_t ride_index) : coaster(engine::IntrusivePointer<NLCoaster>::retained(owning_coaster)) {
    if (coaster == nullptr) {
        return;
    }
    std::string name;
    std::vector<ControlName> names;
    add_control<MainStatusControl>(coaster.get());
    add_control<MainEStopControl>(coaster.get());
    add_control<MainResetControl>(coaster.get(), this);
    add_control<MainOperationModeControl>(coaster.get());
    add_block_station_controls(*coaster);
    add_train_controls(*coaster, ride_index, name);
    add_device_controls(*coaster, name);
    add_special_track_controls(*coaster, names);
    names.clear();
    add_block_controls(*coaster, names);
}

}
