#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "nolimits/commands/park_command_with_index.hpp"
#include "nolimits/park_read_chunks.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct Park;

struct AddSupportTrackPointCommand : ParkCommandWithIndex {
    static engine::IntrusivePointer<NLCommand> create(Park* park, std::int32_t coaster_index, std::int32_t track_index,
                                                    double step_coord, double size, std::uint32_t kind, std::uint8_t properties,
                                                    std::uint32_t color, bool dims_tunnel, engine::FilePath const* path,
                                                    std::array<double, 3> const* parameters);

    PrefabNodeData prefab;
    double step_coord = 0;
    std::array<double, 3> parameters = {};
    std::int32_t coaster_index = 0;
    std::int32_t track_index = 0;
    std::int32_t point_index = -1;
    std::uint32_t color = 0;
    std::uint8_t properties = 0;
    bool dims_tunnel = false;

    AddSupportTrackPointCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_track_index, double new_step_coord,
                                             std::uint32_t kind, std::uint8_t new_properties, double size, std::uint32_t new_color,
                                             bool new_dims_tunnel, engine::FilePath const* path, std::array<double, 3> const* new_parameters);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    std::int32_t inserted_element_index() const override;
};

}
