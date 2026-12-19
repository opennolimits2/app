#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/delete_selected_pick_objects_command.hpp"
#include "nolimits/section.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct SceneObjectInstance;

struct DeleteSelectedPickObjectsCommand : ParkCommand {
    struct DeleteSceneObjectInstancePrimitive : ParkCommand {
        engine::IntrusivePointer<SceneObjectInstance> instance;
        std::int32_t instance_index = 0;

        DeleteSceneObjectInstancePrimitive(Park* owner, SceneObjectInstance* deleted_instance, std::int32_t new_instance_index);
        ~DeleteSceneObjectInstancePrimitive() override;
        bool execute(engine::JobState* job_state) override;
        void undo(engine::JobState* job_state) override;
    };

    struct DeleteVertexPrimitive : ParkCommand {
        engine::IntrusivePointer<engine::RefObject> memento;
        std::int32_t coaster_index = 0;
        std::int32_t track_index = 0;
        std::int32_t vertex_index = 0;

        DeleteVertexPrimitive(Park* owner, std::int32_t new_coaster_index, std::int32_t new_track_index, std::int32_t new_vertex_index);
        ~DeleteVertexPrimitive() override;
        bool execute(engine::JobState* job_state) override;
        void undo(engine::JobState* job_state) override;
    };

    struct DisconnectClosedCircuitPrimitive : ParkCommand {
        std::int32_t coaster_index = 0;
        std::int32_t track_index = 0;

        DisconnectClosedCircuitPrimitive(Park* owner, std::int32_t new_coaster_index, std::int32_t new_track_index);
        bool execute(engine::JobState* job_state) override;
        void undo(engine::JobState* job_state) override;
    };

    struct DeleteCustomTrackPrimitive : ParkCommand {
        std::int32_t coaster_index = 0;
        std::int32_t track_index = 0;
        SegmentSettings segment_settings;
        SectionSettings section_settings;
        engine::IntrusivePointer<engine::RefObject> start_roll_point_memento;
        engine::IntrusivePointer<engine::RefObject> end_roll_point_memento;

        DeleteCustomTrackPrimitive(Park* owner, std::int32_t new_coaster_index, std::int32_t new_track_index);
        bool execute(engine::JobState* job_state) override;
        void undo(engine::JobState* job_state) override;
    };

    struct DeleteSpecialTrackPrimitive : ParkCommand {
        std::unique_ptr<NLSpecialTrack> special_track;
        std::int32_t coaster_index = 0;
        std::int32_t special_track_index = 0;

        DeleteSpecialTrackPrimitive(Park* owner, std::int32_t new_coaster_index, std::int32_t new_special_track_index);
        ~DeleteSpecialTrackPrimitive() override;
        bool execute(engine::JobState* job_state) override;
        void undo(engine::JobState* job_state) override;
    };

    struct MoveTrackPointPrimitive : ParkCommand {
        std::int32_t coaster_index = 0;
        std::int32_t track_index = 0;
        std::int32_t point_index = 0;
        double new_span_position = 0;
        double previous_span_position = 0;

        MoveTrackPointPrimitive(Park* owner, std::int32_t new_coaster_index, std::int32_t new_track_index, std::int32_t new_point_index,
                                           double new_position, double previous_position);
        bool execute(engine::JobState* job_state) override;
        void undo(engine::JobState* job_state) override;
    };

    std::vector<DeletionEntry> entries;

    DeleteSelectedPickObjectsCommand(Park* owner, std::int32_t const* layer_mask);
    ~DeleteSelectedPickObjectsCommand() override;
    void add_entry(DeletionTarget target, std::int32_t outer_index, std::int32_t middle_index, std::int32_t inner_index);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    VertexOutcome remove_vertex_with_dependents(engine::JobState* job_state, NLCoaster& coaster, std::int32_t coaster_index, std::int32_t track_index,
                                                CustomTrack& track, std::int32_t vertex_index, bool& changed);

private:
    template <typename Primitive, typename... Arguments>
    bool add_created(engine::JobState* job_state, Arguments... arguments);
    static bool contains_entry(std::vector<DeletionEntry> const& entries, DeletionTarget target, std::int32_t outer, std::int32_t middle, std::int32_t inner);
    template <typename Element>
    static Element* checked_support(std::vector<std::unique_ptr<Element>> const& elements, std::uint64_t index);
    static double interpolated_span_position(double span, double from, double weight, double to);
};
}
