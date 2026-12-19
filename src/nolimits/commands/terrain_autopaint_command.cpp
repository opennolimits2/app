#include "nolimits/commands/terrain_autopaint_command.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/park.hpp"
#include "nolimits/terrain_edit_record.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <cstdint>

namespace nolimits {
TerrainAutopaintCommand::TerrainAutopaintCommand(Park* owner, bool all_vertices, bool clear_manual_layers, std::int32_t influence_size)
    : ParkCommand(owner), influence_size(influence_size), all(all_vertices), clear_manual_layers(clear_manual_layers) {
    set_name("Autopaint Terrain");
}

TerrainAutopaintCommand::~TerrainAutopaintCommand() = default;

void TerrainAutopaintCommand::undo(engine::JobState* job_state) {
    WaitCursorScope const cursor{engine::gui::is_initialized()};
    auto* const terrain = park->terrain.get();
    ASSERT(terrain != nullptr);
    auto const detached = park->detach_coasters_from_terrain(job_state);
    terrain->begin_modification(influence_size, nullptr, true);
    terrain->restore_previous_vertices(record.get());
    terrain->finish_modification(nullptr, true);
    park->mark_terrain_edited();
    park->attach_coasters_to_terrain(job_state, detached);
    park->update_changes(this);
}
}
