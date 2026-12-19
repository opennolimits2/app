#include "nolimits/commands/terrain_generate_command.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/park.hpp"
#include "nolimits/terrain_edit_record.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
TerrainGenerateCommand::TerrainGenerateCommand(Park* owner, float const* generated_heights, std::int32_t generated_width,
                                                   std::int32_t generated_depth)
    : ParkCommand(owner),
      heights(generated_heights, generated_heights + static_cast<std::size_t>(generated_depth * generated_width)),
      width(generated_width),
      depth(generated_depth) {
    set_name("Generate Terrain");
}

TerrainGenerateCommand::~TerrainGenerateCommand() = default;

bool TerrainGenerateCommand::execute(engine::JobState*) {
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
        auto const width_difference = width - terrain->vertex_count_x;
        auto const depth_difference = depth - terrain->vertex_count_z;
        auto const first_x = width_difference / 2;
        auto first_z = depth_difference / 2;
        if (terrain->vertex_count_z >= 1 && terrain->vertex_count_x >= 1) {
            for (std::int32_t z = 0; z < terrain->vertex_count_z; ++z, ++first_z) {
                for (std::int32_t x = 0; x < terrain->vertex_count_x; ++x) {
                    terrain->set_vertex_height(record.get(), heights[first_z * width + (first_x + x)], x, z, false);
                }
            }
        }
        heights = {};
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

void TerrainGenerateCommand::undo(engine::JobState*) {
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
