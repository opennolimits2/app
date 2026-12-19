#include "nolimits/commands/terrain_paint_layer_command.hpp"

#include "engine/allege.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/park.hpp"
#include "nolimits/terrain_edit_record.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <cmath>
#include <cstdint>
#include <memory>

namespace nolimits {
TerrainPaintLayerCommand::TerrainPaintLayerCommand(Park* owner)
    : ParkCommand(owner) {
    set_name("Paint Layer");
}

TerrainPaintLayerCommand::~TerrainPaintLayerCommand() = default;

bool TerrainPaintLayerCommand::execute(engine::JobState*) {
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
    terrain->finish_modification(nullptr, true);
    park->mark_terrain_edited();
    return has_changes;
}

void TerrainPaintLayerCommand::undo(engine::JobState*) {
    auto* const terrain = park->terrain.get();
    ASSERT(terrain != nullptr);
    terrain->begin_modification(0, nullptr, true);
    terrain->restore_previous_vertices(record.get());
    terrain->finish_modification(nullptr, true);
    park->mark_terrain_edited();
}

void TerrainPaintLayerCommand::paint(TerrainGridIndex hit, bool circular, bool absolute, std::int32_t layer, std::int32_t influence_size,
                                       float strength) {
    auto* const terrain = park->terrain.get();
    if (terrain == nullptr) {
        return;
    }
    auto* const existing = record.get();
    if (existing == nullptr) {
        record = std::make_unique<TerrainEditRecord>();
    }
    terrain->begin_modification(influence_size, record.get(), existing == nullptr);
    auto const count_x = terrain->vertex_count_x;
    auto const count_z = terrain->vertex_count_z;
    if (influence_size == 1) {
        if (strength != 0.0f && hit.z >= 0 && hit.z < count_z && hit.x >= 0 && hit.x < count_x) {
            terrain->set_layer_weight(record.get(), layer, hit.x, hit.z, strength, absolute);
        }
    } else if (influence_size > 1) {
        auto const half = influence_size / 2;
        auto const radius = static_cast<float>(half);
        for (std::int32_t row = 0; row != influence_size; ++row) {
            auto const vertex_z = row - half + hit.z;
            if (vertex_z < 0 || vertex_z >= count_z) {
                continue;
            }
            auto const z_distance = vertex_z - hit.z;
            for (auto offset = -half; offset != influence_size - half; ++offset) {
                auto const vertex_x = offset + hit.x;
                if (vertex_x < 0 || vertex_x >= count_x) {
                    continue;
                }
                auto const distance = std::sqrt(static_cast<float>(offset * offset + z_distance * z_distance));
                auto const falloff = engine::unit_clamped(1.0f - distance / radius);
                auto const value = strength * (circular || falloff <= 0.0f ? falloff : 1.0f);
                if (value == 0.0f) {
                    continue;
                }
                terrain->set_layer_weight(record.get(), layer, vertex_x, vertex_z, value, absolute);
            }
        }
    }
    terrain->finish_modification(record.get(), false);
    park->mark_terrain_edited();
    park->update_changes(nullptr);
}
}
