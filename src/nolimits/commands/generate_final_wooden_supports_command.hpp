#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/supports.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct Park;

struct UndoRailConnector {
    std::int32_t track_index = 0;
    std::int32_t point_index = 0;
    double distance = 0;
    PrefabNodeData prefab = {.kind = 2};
    std::uint8_t properties = 0;
    std::uint32_t color = 0;
    bool dims_tunnel = false;
};

struct GenerateFinalWoodenSupportsCommand : ParkCommand {
    std::int32_t coaster_index = 0;
    std::int32_t beams_created = 0;
    std::int32_t free_nodes_created = 0;
    std::int32_t footers_created = 0;
    bool clear_previous = false;
    bool first_execution = true;
    std::vector<OwnedFreeNode> redo_free_nodes;
    std::vector<OwnedFooterNode> redo_footer_nodes;
    std::vector<OwnedSupportBeam> redo_beams;
    std::vector<UndoRailConnector> undo_rascs;

    GenerateFinalWoodenSupportsCommand(Park* owner, std::int32_t new_coaster_index, bool new_clear_previous);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;

private:
    template <typename Owned, typename Size, typename Insert>
    static bool restore_nodes(std::int32_t created, std::vector<Owned>& redo, Size current_size, Insert insert, bool changed);
};
}
