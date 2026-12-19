#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/section.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct Park;
struct RollPoint;

struct ConnectCommand : ParkCommand {
    static engine::IntrusivePointer<NLCommand> create(Park* park, std::int32_t coaster, std::int32_t second, std::int32_t third,
                                                    std::int32_t fourth, std::int32_t fifth, std::int32_t sixth, std::int32_t seventh);

    std::int32_t coaster_index = 0;
    std::int32_t first_track_index = 0;
    std::int32_t second_track_index = 0;
    std::int32_t end_special_track_index = 0;
    std::int32_t end_special_connection_index = 0;
    std::int32_t start_special_track_index = 0;
    std::int32_t start_special_connection_index = 0;
    std::int32_t second_track_vertex_count = 0;
    std::int32_t second_track_point_count = 0;
    bool closed_circuit = false;
    bool connected_start_to_special_track = false;
    bool connected_end_to_special_track = false;
    bool merged_tracks = false;
    bool inserted_two_vertices = false;
    SegmentSettings segment_settings;
    SectionSettings section_settings;
    engine::IntrusivePointer<engine::RefObject> second_track_end_roll_memento;
    engine::IntrusivePointer<engine::RefObject> first_track_start_roll_memento;
    engine::IntrusivePointer<engine::RefObject> first_track_end_roll_memento;

    ConnectCommand(Park* owner, std::int32_t coaster, std::int32_t second, std::int32_t third, std::int32_t fourth, std::int32_t fifth,
                     std::int32_t sixth, std::int32_t seventh);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;

private:
    static void restore_and_clear(RollPoint* roll_point, engine::IntrusivePointer<engine::RefObject>& memento);
};

}
