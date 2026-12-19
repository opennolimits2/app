#pragma once

#include "engine/file_path.hpp"
#include "nolimits/commands/park_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct Park;

struct AtomizedPrefab {
    std::int32_t track_index = 0;
    std::int32_t point_index = 0;
    engine::FilePath path;
    std::uint8_t properties = 0;
    std::int32_t color = 0;
    std::int32_t footer_node_count = 0;
    std::int32_t beam_count = 0;
    std::int32_t free_node_count = 0;
};

struct AtomizePrefabsCommand : ParkCommand {
    std::vector<AtomizedPrefab> prefabs;
    std::int32_t coaster_index = 0;
    bool first_execution = true;

    AtomizePrefabsCommand(Park* owner, std::int32_t index);
    ~AtomizePrefabsCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;

private:
    template <typename Node>
    static Node* checked_node(std::vector<std::unique_ptr<Node>> const& nodes, std::uint64_t index);
};
}
