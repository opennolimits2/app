#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/allege.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/final_render_model_loading.hpp"
#include "nolimits/script_track_triggers.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_point.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>

namespace nolimits::nativemethods::com::nolimitscoaster {
namespace {


double wrapped_trigger_distance(double offset, double distance, double length, bool closed) {
    auto const shifted = offset + distance;
    auto const wrapped = std::fmod(shifted, length);
    auto const keep = !closed || !(length >= 0x1p-22);
    auto const folded = keep ? shifted : wrapped;
    auto const limited = folded < length ? folded : length;
    return folded > 0.0 ? limited : 0.0;
}
}

void track_trigger_native_find_coaster_parent_id(VMState* state) {
    auto const entity = state->native_pop_int();
    auto const* trigger =
        static_cast<NLTrackTrigger const*>(resolve_native_object(state, static_cast<std::uint32_t>(entity), track_trigger_interface()));
    std::int32_t parent = 0;
    if (trigger != nullptr) {
        SimulationLock const lock;
        if (trigger->point != nullptr && trigger->point->base_track != nullptr) {
            if (auto const* coaster = trigger->point->base_track->coaster(); coaster != nullptr) {
                parent = coaster->entity_id;
            }
        }
    }
    state->native_push_int(parent);
}

void track_trigger_native_add_track_trigger_at_position_with_offset(VMState* state) {
    auto const offset = state->native_pop_double();
    auto const position = state->native_pop_double();
    auto const track_index = state->native_pop_int();
    auto const entity = state->native_pop_int();
    std::int32_t trigger_entity = 0;
    if (auto* const coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)); coaster != nullptr) {
        SimulationLock const lock;
        if (track_index >= 0 && track_index < static_cast<std::int32_t>(coaster->tracks.size())) {
            auto const& track = coaster->track_at(static_cast<std::uint32_t>(track_index));
            auto const distance = track.trace_distance(TrackTrace::center, StepCoord{.value = position});
            auto const length = track.trace_length(TrackTrace::center);
            auto const closed = track.is_closed_circuit();
            auto const coord = track.step_coord_from_distance(TrackTrace::center, wrapped_trigger_distance(offset, distance, length, closed));
            auto const vertex_position = track.vertex_span_position_from_step_coord(coord);
            engine::IntrusivePointer<TrackTriggerPoint> const point{new TrackTriggerPoint(vertex_position, TriggerType::none)};
            track.base_track->add_track_point(point.get());
            trigger_entity = point->trigger->entity_id;
            auto triggers_reference = state->native_get_native_object(&script_track_triggers_native_type());
            if (triggers_reference.get() == nullptr) {
                auto* const created = new ScriptTrackTriggers;
                triggers_reference = engine::IntrusivePointer<engine::RefObject>{created};
                state->native_set_native_object(&script_track_triggers_native_type(), created);
            }
            ASSERT(triggers_reference.get() != nullptr);
            auto* const list = dynamic_cast<ScriptTrackTriggers*>(triggers_reference.get());
            ASSERT(list != nullptr);
            list->triggers.push_back(point);
        }
    }
    state->native_push_int(trigger_entity);
}
}
