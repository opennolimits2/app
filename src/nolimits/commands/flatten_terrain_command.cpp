#include "nolimits/commands/flatten_terrain_command.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/park.hpp"
#include "nolimits/terrain_edit_record.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <memory>

namespace nolimits {
FlattenTerrainCommand::FlattenTerrainCommand(Park* owner, bool all_vertices)
    : ParkCommand(owner), all(all_vertices) {
    set_name("Flatten Terrain");
}

FlattenTerrainCommand::~FlattenTerrainCommand() = default;

bool FlattenTerrainCommand::execute(engine::JobState*) {
    auto* const terrain = park->terrain.get();
    if (terrain == nullptr) {
        return false;
    }
    WaitCursorScope const cursor{engine::gui::is_initialized()};
    engine::gui::Rect changed_region;
    if (record != nullptr) {
        terrain->begin_modification(0, nullptr, true);
        terrain->restore_changed_vertices(record.get());
        changed_region = terrain->dirty_rect;
        terrain->finish_modification(nullptr, true);
    } else {
        record = std::make_unique<TerrainEditRecord>();
        terrain->begin_modification(0, record.get(),true);
        terrain->average_vertices(record.get(), all);
        changed_region = terrain->dirty_rect;
        terrain->finish_modification(record.get(),true);
        if (record->is_empty()) {
            return false;
        }
    }
    park->add_changed_terrain_rect(&changed_region);
    park->mark_terrain_edited();
    return true;
}

void FlattenTerrainCommand::undo(engine::JobState*) {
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
