#include "engine/allege.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/branch_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/nativemethods/native_methods.hpp"
#include "nolimits/special_track.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits::nativemethods::com::nolimitscoaster {
namespace {

using engine::nlvm::array_elements_word;

struct ScriptSpecialTrack {
    NLCoaster* coaster = nullptr;
    std::int32_t index = 0;
};

ScriptSpecialTrack script_special_track(VMState* state, RuntimeMethod const* method) {
    auto const& native = method->native_object<SpecialTrack>();
    auto const handle = state->native_pop_reference();
    auto const entity = state->native_get_int_field(handle, &native.coaster);
    auto const index = state->native_get_int_field(handle, &native.special_track_index);
    return {.coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)), .index = index};
}

template <typename Value, auto read>
void push_special_track_value(VMState* state, RuntimeMethod const* method, Value fallback) {
    state->native_method = method;
    auto const script = script_special_track(state, method);
    auto value = fallback;
    if (script.coaster != nullptr) {
        SimulationLock const lock;
        if (auto const* special_track = script.coaster->special_track_in(script.index); special_track != nullptr) {
            value = read(*special_track);
        }
    }
    if constexpr (std::is_floating_point_v<Value>) {
        state->native_push_float(value);
    } else {
        state->native_push_int(value);
    }
    state->native_method = nullptr;
}

std::int32_t moveable_branch_count(NLSpecialTrack const& special_track) {
    auto const& branches = special_track.branch_tracks;
    auto const size = branches.size();
    std::int32_t count = 0;
    for (std::int32_t index = 0; index < static_cast<std::int32_t>(size); ++index) {
        auto const position = std::size_t{static_cast<std::uint32_t>(index)};
        ASSERT_VECTOR_INDEX(position, size);
        count += branches[position]->movable_branch ? 1 : 0;
    }
    return count;
}

}

void special_track_can_change_switch_direction(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const script = script_special_track(state, method);
    std::int32_t possible = 0;
    if (script.coaster != nullptr) {
        SimulationLock const lock;
        if (script.coaster->operating_mode == OperatingMode::scripted) {
            if (auto const* special_track = script.coaster->special_track_in(script.index); special_track != nullptr) {
                possible = special_track->is_selectable() ? 1 : 0;
            }
        }
    }
    state->native_push_int(possible);
    state->native_method = nullptr;
}

void special_track_can_change_manual_switch_direction(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const script = script_special_track(state, method);
    std::int32_t possible = 0;
    if (script.coaster != nullptr) {
        SimulationLock const lock;
        if (script.coaster->manual_switching_possible()) {
            if (auto const* special_track = script.coaster->special_track_in(script.index);
                special_track != nullptr && special_track->can_manual_switch_direction) {
                possible = special_track->is_selectable() ? 1 : 0;
            }
        }
    }
    state->native_push_int(possible);
    state->native_method = nullptr;
}

void special_track_get_number_of_switch_directions(VMState* state, RuntimeMethod const* method) {
    push_special_track_value<std::int32_t, [](NLSpecialTrack const& special_track) { return special_track.state_count(); }>(state, method, 0);
}

void special_track_get_moveable_branch_count(VMState* state, RuntimeMethod const* method) {
    push_special_track_value<std::int32_t, &moveable_branch_count>(state, method, 0);
}

void special_track_get_set_switch_direction(VMState* state, RuntimeMethod const* method) {
    push_special_track_value<std::int32_t, [](NLSpecialTrack const& special_track) { return special_track.target_state; }>(state, method, -1);
}

void special_track_get_switch_direction(VMState* state, RuntimeMethod const* method) {
    push_special_track_value<std::int32_t, [](NLSpecialTrack const& special_track) { return special_track.state; }>(state, method, -1);
}

void special_track_get_switch_time(VMState* state, RuntimeMethod const* method) {
    push_special_track_value<float, [](NLSpecialTrack const& special_track) { return special_track.switch_time; }>(state, method, -1.0f);
}

void special_track_get_visible_switch_state(VMState* state, RuntimeMethod const* method) {
    push_special_track_value<float, [](NLSpecialTrack const& special_track) { return special_track.eased_position; }>(state, method, -1.0f);
}

void special_track_set_can_manual_switch_direction(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const enabled = state->native_pop_int();
    auto const script = script_special_track(state, method);
    if (script.coaster != nullptr) {
        SimulationLock const lock;
        if (script.coaster->operating_mode == OperatingMode::scripted) {
            if (auto* special_track = script.coaster->special_track_in(script.index); special_track != nullptr) {
                special_track->can_manual_switch_direction = enabled != 0;
            }
        }
    }
    state->native_method = nullptr;
}

void special_track_set_manual_switch_direction(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const direction = state->native_pop_int();
    auto const script = script_special_track(state, method);
    std::int32_t switched = 0;
    if (script.coaster != nullptr) {
        SimulationLock const lock;
        if (script.coaster->manual_switching_possible()) {
            if (auto* special_track = script.coaster->special_track_in(script.index);
                special_track != nullptr && special_track->can_manual_switch_direction) {
                switched = special_track->switch_to(direction);
            }
        }
    }
    state->native_push_int(switched);
    state->native_method = nullptr;
}

void special_track_set_switch_direction(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const direction = state->native_pop_int();
    auto const script = script_special_track(state, method);
    std::int32_t switched = 0;
    if (script.coaster != nullptr) {
        SimulationLock const lock;
        if (script.coaster->operating_mode == OperatingMode::scripted) {
            if (auto* special_track = script.coaster->special_track_in(script.index); special_track != nullptr) {
                switched = special_track->switch_to(direction);
            }
        }
    }
    state->native_push_int(switched);
    state->native_method = nullptr;
}

void special_track_get_moveable_branch_matrix(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = method->native_object<SpecialTrack>();
    auto const self = state->native_get_this_reference();
    auto const branch = state->native_get_int_argument(1);
    auto const entity = state->native_get_int_field(self.handle, &native.coaster);
    auto const index = state->native_get_int_field(self.handle, &native.special_track_index);
    engine::nlvm::ProtectedReference result;
    if (branch >= 0) {
        if (auto* const coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)); coaster != nullptr) {
            engine::Matrix4x3rm<float> track_frame;
            engine::Matrix4x3rm<float> branch_frame;
            auto found = false;
            {
                SimulationLock const lock;
                if (auto const* const special_track = coaster->special_track_in(index); special_track != nullptr) {
                    auto const& branches = special_track->branch_tracks;
                    auto const count = static_cast<std::int32_t>(branches.size());
                    if (branch < count && count - 1 >= 0) {
                        auto const position = std::size_t{static_cast<std::uint32_t>(branch)};
                        ASSERT_VECTOR_INDEX(position, branches.size());
                        auto const* const branch_track = branches[position].get();
                        if (branch_track->movable_branch &&
                            static_cast<std::uint32_t>(branch) <= static_cast<std::uint32_t>(count - 1)) {
                            engine::convert<float, double>(special_track->frame, track_frame);
                            engine::convert<float, double>(branch_track->local_frame, branch_frame);
                            found = true;
                        }
                    }
                }
            }
            if (found) {
                result = native.matrix_fields.create(state);
                if (result.handle == 0) {
                    state->throw_null_pointer_exception(state->instruction_pointer);
                }
                auto const elements = state->object_words(result.handle)[native.matrix_fields.elements.word];
                if (elements == 0) {
                    state->throw_null_pointer_exception(state->instruction_pointer);
                }
                auto const product = track_frame * branch_frame;
                auto matrix = state->object_field<engine::Matrix4x4<float>>(elements, array_elements_word);
                engine::convert_to_matrix4x4<float, float>(product, matrix);
                state->set_object_field(elements, array_elements_word, matrix);
            }
        }
    }
    state->native_return_reference(result);
}
}
