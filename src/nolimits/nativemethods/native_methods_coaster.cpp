#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/allege.hpp"
#include "engine/v_string_w.hpp"
#include "engine/wide_string.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/play_frame.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track_position.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits::nativemethods::com::nolimitscoaster {
namespace {
enum class ScriptBlockSystemMode {
    offline = -1,
    automatic = 0,
    semi_manual = 1,
    full_manual = 2,
};

constexpr std::uint32_t first_block_event_type = 3;
constexpr std::uint32_t BLOCK_EVENT_TYPE_COUNT = 5;
constexpr std::size_t MAXIMUM_ARRAY_LENGTH = 0x7ffffffc;
constexpr std::int32_t NO_TRACK_INDEX = -1;
constexpr std::int32_t NO_SPECIAL_TRACK = -1;

using TempString = engine::TempStringTemplate<256>;

NLSpecialTrack* special_track_at(NLCoaster const& coaster, std::size_t index) {
    auto const size = coaster.special_tracks.size();
    ASSERT_VECTOR_INDEX(index, size);
    return coaster.special_tracks[index].get();
}
}

void coaster_intern_get_name(VMState* state) {
    engine::nlvm::ProtectedReference result;
    auto const entity = static_cast<std::uint32_t>(state->native_get_int_argument(0));
    TempString copy;
    if (auto const* coaster = coaster_for_entity(state, entity); coaster != nullptr) {
        {
            SimulationLock const lock;
            TempString converted;
            converted.assign_utf8_string(coaster->name());
            copy.assign(converted.c_str());
        }
        result = state->native_create_string(copy);
    }
    state->native_return_reference(result);
}

void coaster_intern_native_get_section_id_with_block_or_section_name(VMState* state) {
    auto const name_handle = state->native_pop_reference();
    auto const entity = state->native_pop_int();
    std::int32_t section = 0;
    std::string name;
    if (name_handle != 0) {
        state->native_get_utf8_string(name_handle, &name);
        if (!name.empty()) {
            if (auto const* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)); coaster != nullptr) {
                SimulationLock const lock;
                if (coaster->block_system != nullptr) {
                    section = coaster->block_system->section_identifier_by_name(name);
                }
            }
        }
    }
    state->native_push_int(section);
}

void coaster_intern_native_get_block_or_section_node_name_with_section_id(VMState* state) {
    auto const entity = static_cast<std::uint32_t>(state->native_get_int_argument(0));
    auto const section_identifier = static_cast<std::uint32_t>(state->native_get_int_argument(1));
    engine::nlvm::ProtectedReference result;
    if (auto* const coaster = coaster_for_entity(state, entity); coaster != nullptr) {
        SimulationLock const lock;
        if (auto* const block_system = coaster->block_system.get(); block_system != nullptr) {
            NLSection* section = nullptr;
            if (auto* const node = block_system->block_of_section(section_identifier); node != nullptr) {
                section = node->section;
            } else {
                section = block_system->section_by_identifier(section_identifier);
            }
            if (section != nullptr) {
                result = state->native_create_string_from_utf8(section->section_settings()->name());
            }
        }
    }
    state->native_return_reference(result);
}

void coaster_intern_native_get_special_track_index_with_name(VMState* state) {
    auto const name_handle = state->native_pop_reference();
    auto const entity = state->native_pop_int();
    auto index = NO_SPECIAL_TRACK;
    if (name_handle != 0) {
        std::string name;
        state->native_get_utf8_string(name_handle, &name);
        if (!name.empty()) {
            if (auto const* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)); coaster != nullptr) {
                SimulationLock const lock;
                index = coaster->special_track_index_with_name(name);
            }
        }
    }
    state->native_push_int(index);
}

void coaster_intern_native_get_special_track_name_for_index(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    engine::nlvm::ProtectedReference result;
    auto const index = state->native_get_int_argument(1);
    auto const entity = static_cast<std::uint32_t>(state->native_get_int_argument(0));
    if (index >= 0) {
        if (auto const* coaster = coaster_for_entity(state, entity); coaster != nullptr) {
            std::string name;
            auto found = false;
            {
                SimulationLock const lock;
                if (index < static_cast<std::int32_t>(coaster->special_tracks.size())) {
                    name = special_track_at(*coaster, static_cast<std::uint32_t>(index))->name();
                    found = true;
                }
            }
            if (found) {
                result = state->native_create_string_from_utf8(name);
            }
        }
    }
    state->native_return_reference(result);
}

void coaster_intern_find_nearest_track(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Coaster>();
    auto const track_pos = state->native_pop_reference();
    auto const maximum_distance = state->native_pop_float();
    auto const position = state->native_pop_reference();
    auto const entity = state->native_pop_int();
    std::int32_t found = 0;
    if (position != 0 && track_pos != 0) {
        NLTrackPos nearest;
        auto const point = state->object_field<engine::Vector3<float>>(position, native.vector3f_fields.x.word);
        if (auto* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)); coaster != nullptr) {
            SimulationLock const lock;
            float nearest_distance;
            if (coaster->nearest_track_point(false, false, &point, maximum_distance, maximum_distance > 0.0f, false, &nearest_distance, &nearest)) {
                auto const track_index = coaster->find_track_index(&nearest.track);
                if (track_index != NO_TRACK_INDEX) {
                    state->native_set_int_field(track_pos, &native.track_pos_coaster, coaster->entity_id);
                    state->native_set_double_field(track_pos, &native.track_pos_position, nearest.step_coord.value);
                    state->native_set_int_field(track_pos, &native.track_pos_track_index, track_index);
                    found = 1;
                }
            }
        }
    }
    state->native_push_int(found);
    state->native_method = nullptr;
}

void coaster_intern_find_nearest_train(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Coaster>();
    auto const maximum_distance = state->native_pop_float();
    auto const position = state->native_pop_reference();
    auto const entity = state->native_pop_int();
    std :: int32_t train = -1;
    if (position != 0) {
        auto const point = state->object_field<engine::Vector3<float>>(position, native.vector3f_fields.x.word);
        if (auto const* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)); coaster != nullptr) {
            SimulationLock const lock;
            train = coaster->nearest_train_index(point, maximum_distance);
        }
    }
    state->native_push_int(train);
    state->native_method = nullptr;
}

void coaster_can_set_block_system_mode(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const mode = static_cast<ScriptBlockSystemMode>(state->native_pop_int());
    auto const* coaster = coaster_of_this(state, method);
    std::int32_t possible = 0;
    if (coaster != nullptr) {
        SimulationLock const lock;
        if (mode == ScriptBlockSystemMode::full_manual) {
            possible = coaster->can_set_full_manual_mode(nullptr, true) ? 1 : 0;
        } else if (mode == ScriptBlockSystemMode::semi_manual) {
            possible = coaster->can_set_block_mode(nullptr, true, true) ? 1 : 0;
        } else if (mode == ScriptBlockSystemMode::automatic) {
            possible = coaster->can_set_block_mode(nullptr, false, true) ? 1 : 0;
        }
    }
    state->native_push_int(possible);
    state->native_method = nullptr;
}

void coaster_request_reset(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    if (auto* coaster = coaster_of_this(state, method); coaster != nullptr) {
        {
            SimulationLock const lock;
            coaster->scripts_restart_requested = true;
        }
        std::atomic_ref{hot_reload_pending}.store(true, std::memory_order_release);
    }
    state->native_method = nullptr;
}

void coaster_set_block_system_mode(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const mode = static_cast<ScriptBlockSystemMode>(state->native_pop_int());
    auto* coaster = coaster_of_this(state, method);
    std::int32_t changed = 0;
    if (coaster != nullptr) {
        SimulationLock const lock;
        if (mode == ScriptBlockSystemMode::full_manual) {
            if (coaster->can_set_full_manual_mode(nullptr, true)) {
                coaster->set_block_mode(BlockMode::full_manual);
                changed = 1;
            }
        } else if (mode == ScriptBlockSystemMode::semi_manual) {
            if (coaster->can_set_block_mode(nullptr, true, true)) {
                coaster->set_block_mode(BlockMode::manual);
                changed = 1;
            }
        } else if (mode == ScriptBlockSystemMode::automatic) {
            if (coaster->can_set_block_mode(nullptr, false, true)) {
                coaster->set_block_mode(BlockMode::automatic);
                changed = 1;
            }
        }
    }
    state->native_push_int(changed);
    state->native_method = nullptr;
}

void coaster_set_emergency_stop(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const active = state->native_pop_int() != 0;
    if (auto* coaster = coaster_of_this(state, method); coaster != nullptr) {
        SimulationLock const lock;
        if (active != coaster->emergency_stop) {
            if (coaster->can_release_emergency_stop(nullptr)) {
                coaster->set_emergency_stop(active);
            }
        }
    }
    state->native_method = nullptr;
}

void coaster_intern_native_get_scripted_block_system_events(VMState* state) {
    engine::nlvm::ProtectedReference result;
    auto const entity = static_cast<std::uint32_t>(state->native_get_int_argument(0));
    std::vector<std::int32_t> values;
    if (auto* const coaster = coaster_for_entity(state, entity); coaster != nullptr) {
        SimulationLock const lock;
        auto const& events = coaster->events;
        if (coaster->operating_mode == OperatingMode::scripted && !events.empty()) {
            auto const count = static_cast<std::int32_t>(events.size());
            if (count >= 1) {
                values.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(1 | (count << 1)))));
                for (std::size_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
                    auto const size = events.size();
                    ASSERT_VECTOR_INDEX(index, size);
                    auto const& event = events[index];
                    auto const type = static_cast<std::uint32_t>(event.type);
                    if (type - first_block_event_type >= BLOCK_EVENT_TYPE_COUNT) {
                        continue;
                    }
                    values.push_back(static_cast<std::int32_t>(type));
                    values.push_back(event.parameter);
                }
            }
        }
    }
    if (!values.empty()) {
        auto const length = std::min(values.size(), MAXIMUM_ARRAY_LENGTH);
        result = state->native_create_int_array(static_cast<std::int32_t>(length), values.data());
    }
    state->native_return_reference(result);
}
}
