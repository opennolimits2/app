#include "nolimits/commands/terrain_autopaint_command.hpp"

#include "engine/gui/gui.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/terrain_set_height_command.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/park.hpp"
#include "nolimits/terrain_edit_record.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {

template <typename Visitor>
void Terrain::visit_all_vertices(Visitor visit) {
    auto const count_x = vertex_count_x;
    auto const count_z = vertex_count_z;
    if (count_z < 1 || count_x < 1) {
        return;
    }
    for (std::int32_t z = 0; z != count_z; ++z) {
        for (std::int32_t x = 0; x != count_x; ++x) {
            visit(x, z);
        }
    }
}

template <typename Visitor>
void Terrain::visit_selected_vertices(Visitor visit) {
    auto index = first_selected_vertex();
    while (index != -1) {
        auto const x = index / vertex_count_z;
        auto const z = index - x * vertex_count_z;
        visit(x, z);
        index = next_selected_vertex(index);
    }
}

bool TerrainSetHeightCommand::execute(engine::JobState*) {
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
        if (all != 0) {
            terrain->visit_all_vertices([&](std::int32_t x, std::int32_t z) { terrain->set_vertex_height(record.get(), height, x, z, false); });
        } else {
            terrain->visit_selected_vertices([&](std::int32_t x, std::int32_t z) { terrain->set_vertex_height(record.get(), height, x, z, false); });
        }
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

bool TerrainAutopaintCommand::execute(engine::JobState* job_state) {
    auto* const terrain = park->terrain.get();
    if (terrain == nullptr) {
        return false;
    }
    WaitCursorScope const cursor{engine::gui::is_initialized()};
    auto const detached = park->detach_coasters_from_terrain(job_state);
    if (record != nullptr) {
        terrain->begin_modification(influence_size, nullptr, true);
        terrain->restore_changed_vertices(record.get());
        terrain->finish_modification(nullptr, true);
    } else {
        record = std::make_unique<TerrainEditRecord>();
        terrain->begin_modification(influence_size, record.get(), true);
        auto const request = [&](std::int32_t x, std::int32_t z) { terrain->request_autopaint(record.get(), x, z, clear_manual_layers); };
        if (all) {
            terrain->visit_all_vertices(request);
        } else {
            terrain->visit_selected_vertices(request);
        }
        terrain->finish_modification(record.get(), true);
        if (record->is_empty()) {
            park->attach_coasters_to_terrain(job_state, detached);
            park->update_changes(this);
            return false;
        }
    }
    park->mark_terrain_edited();
    park->attach_coasters_to_terrain(job_state, detached);
    park->update_changes(this);
    return true;
}

}
