#include "nolimits/commands/terrain_set_height_command.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/park.hpp"
#include "nolimits/terrain_edit_record.hpp"
#include "nolimits/wait_cursor_scope.hpp"

namespace nolimits {
TerrainSetHeightCommand::TerrainSetHeightCommand(Park* owner, bool all_vertices, float new_height)
    : ParkCommand(owner), height(new_height), all(all_vertices) {
    set_name("Set Terrain Height");
}

TerrainSetHeightCommand::~TerrainSetHeightCommand() = default;

void TerrainSetHeightCommand::undo(engine::JobState*) {
    WaitCursorScope const cursor{engine::gui::is_initialized()};
    auto* const terrain = park->terrain.get();
    ASSERT(terrain != nullptr);
    terrain->begin_modification(0, nullptr, true);
    terrain->restore_previous_vertices(record.get());
    auto const changed_region = terrain->dirty_rect;
    terrain->finish_modification(nullptr, true);
    park->add_changed_terrain_rect(&changed_region);
    park->mark_terrain_edited();
}
}
