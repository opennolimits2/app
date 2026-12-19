#include "nolimits/commands/terrain_modify_height_command.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/park.hpp"
#include "nolimits/terrain_edit_record.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
TerrainModifyHeightCommand::TerrainModifyHeightCommand(Park* owner)
    : ParkCommand(owner) {
    set_name("Modify Terrain");
}

TerrainModifyHeightCommand::~TerrainModifyHeightCommand() = default;

bool TerrainModifyHeightCommand::execute(engine::JobState*) {
    if (record == nullptr) {
        return false;
    }
    auto const has_changes = !record->is_empty();
    if (!executed) {
        executed = true;
        return has_changes;
    }
    auto* const terrain = park->terrain.get();
    ASSERT(terrain != nullptr);
    terrain->begin_modification(0, nullptr, true);
    terrain->restore_changed_vertices(record.get());
    auto const changed_region = terrain->dirty_rect;
    terrain->finish_modification(nullptr, true);
    park->add_changed_terrain_rect(&changed_region);
    park->mark_terrain_edited();
    return has_changes;
}

void TerrainModifyHeightCommand::undo(engine::JobState*) {
    auto* const terrain = park->terrain.get();
    ASSERT(terrain != nullptr);
    terrain->begin_modification(0, nullptr, true);
    terrain->restore_previous_vertices(record.get());
    auto const changed_region = terrain->dirty_rect;
    terrain->finish_modification(nullptr, true);
    park->add_changed_terrain_rect(&changed_region);
    park->mark_terrain_edited();
}

void TerrainModifyHeightCommand::modify(std::int32_t amount, std::int32_t influence_size, bool smooth_result, bool limit_to_extremes) {
    auto* const terrain = park->terrain.get();
    if (terrain == nullptr) {
        return;
    }
    auto* const existing = record.get();
    if (existing == nullptr) {
        record = std::make_unique<TerrainEditRecord>();
    }
    terrain->begin_modification(influence_size, record.get(), existing == nullptr);
    terrain->modify_heights(record.get(), amount, smooth_result, limit_to_extremes);
    auto const changed_region = terrain->dirty_rect;
    terrain->finish_modification(record.get(),false);
    park->add_changed_terrain_rect(&changed_region);
    park->mark_terrain_edited();
    park->update_changes(nullptr);
}
}
