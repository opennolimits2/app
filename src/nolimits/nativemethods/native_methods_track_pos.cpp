#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_position.hpp"

#include <array>
#include <cstdint>

namespace nolimits::nativemethods::com::nolimitscoaster {
namespace {
using engine::nlvm::array_elements_word;
constexpr std::int32_t VECTOR_COMPONENT_COUNT = 3;
}

void track_pos_intern_get_center_rails_pos(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<TrackPos>();
    auto const vector = state->native_pop_reference();
    auto const position = state->native_pop_double();
    auto const track_index = state->native_pop_int();
    auto const entity = state->native_pop_int();
    if (vector != 0) {
        if (auto const* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)); coaster != nullptr) {
            engine::Matrix4x3rm<double> frame;
            auto found = false;
            {
                SimulationLock const lock;
                if (coaster->has_track(track_index)) {
                    coaster->track_at(static_cast<std::uint32_t>(track_index)).frame_at(TrackTrace::center, StepCoord{position}, true, frame);
                    found = true;
                }
            }
            if (found) {
                std::array<float, 3> const components = {static_cast<float>(frame.rows[0][3]), static_cast<float>(frame.rows[1][3]),
                                                         static_cast<float>(frame.rows[2][3])};
                state->native_set_float_fields(vector, VECTOR_COMPONENT_COUNT, &native.vector3f_fields.x, components.data());
            }
        }
    }
    state->native_method = nullptr;
}

void track_pos_intern_get_center_rails_matrix(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const matrix = state->native_pop_reference();
    auto const position = state->native_pop_double();
    auto const track_index = state->native_pop_int();
    auto const entity = state->native_pop_int();
    if (matrix != 0) {
        if (auto const* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)); coaster != nullptr) {
            engine::Matrix4x3rm<double> frame;
            auto found = false;
            {
                SimulationLock const lock;
                if (coaster->has_track(track_index)) {
                    coaster->track_at(static_cast<std::uint32_t>(track_index)).frame_at(TrackTrace::center, StepCoord{position}, true, frame);
                    found = true;
                }
            }
            if (found) {
                auto* const elements = state->checked_object_words(matrix) + array_elements_word;
                auto converted = engine::nlvm::load_value<engine::Matrix4x4<float>>(elements);
                engine::convert_to_matrix4x4(frame, converted);
                engine::nlvm::store_value(elements, converted);
            }
        }
    }
    state->native_method = nullptr;
}

void track_pos_intern_move_on_center_rails(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<TrackPos>();
    auto const distance = state->native_pop_double();
    auto const track_pos = state->native_pop_reference();
    auto const entity = state->native_get_int_field(track_pos, &native.coaster);
    auto const track_index = state->native_get_int_field(track_pos, &native.track_index);
    auto const start = state->native_get_double_field(track_pos, &native.position);
    auto result = start;
    if (auto* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)); coaster != nullptr) {
        auto moved_index = track_index;
        {
            SimulationLock const lock;
            if (coaster->has_track(track_index)) {
                NLTrackPos moved;
                moved.assign(StepCoord{result}, coaster->track_at(static_cast<std::uint32_t>(track_index)));
                if (coaster->move_position(distance, moved, TrackTrace::center, false, nullptr)) {
                    result = moved.step_coord.value;
                    moved_index = coaster->find_track_index(&moved.track);
                }
            }
        }
        if (moved_index != track_index) {
            state->native_set_int_field(track_pos, &native.track_index, moved_index);
        }
    }
    if (result != start) {
        state->native_set_double_field(track_pos, &native.position, result);
    }
    state->native_method = nullptr;
}
}
