#include "nolimits/commands/terrain_settings_command.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui.hpp"
#include "engine/job_state.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/terrain_settings_dialog.hpp"
#include "nolimits/terrain_vertex.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::int32_t job_message_level = 10;
}

TerrainSettingsCommand::TerrainSettingsCommand(Park* owner, TerrainSettings const& next, TerrainSettings const& previous)
    : ParkCommand(owner), next(next), previous(previous) {
    set_name("Terrain Settings");
}

engine::IntrusivePointer<NLCommand> TerrainSettingsCommand::create(Park* park) {
    if (park == nullptr || park->terrain == nullptr) {
        return {};
    }
    auto* const terrain = park->terrain.get();
    TerrainSettings previous;
    engine::IntrusivePointer<TerrainSettingsDialog> const dialog(new TerrainSettingsDialog());
    for (std::size_t index = 0; index != previous.layers.size(); ++index) {
        auto& layer = terrain->texture_layers[index];
        layer.assign_unique_id();
        dialog->layers[index].assign(layer);
        previous.layers[index].assign(layer);
    }
    dialog->layer_count = terrain->layer_count;
    previous.layer_count = terrain->layer_count;
    assign_water_texture_settings(dialog->water, terrain->water);
    assign_water_texture_settings(previous.water, dialog->water);
    previous.vertices.assign(terrain->vertices.begin(), terrain->vertices.begin() + terrain->vertex_count);
    if (dialog->run_modal() != engine::gui::DialogResult::accepted) {
        return {};
    }
    auto next = previous;
    for (std::size_t index = 0; index != next.layers.size(); ++index) {
        next.layers[index].assign(dialog->layers[index]);
    }
    next.layer_count = dialog->layer_count;
    assign_water_texture_settings(next.water, dialog->water);
    std::array<std::int32_t, 8> previous_indices;
    previous_indices.fill(-1);
    for (std::int32_t index = 0; index < next.layer_count; ++index) {
        for (std::int32_t candidate = 0; candidate < previous.layer_count; ++candidate) {
            if (next.layers[static_cast<std::size_t>(index)].id == previous.layers[static_cast<std::size_t>(candidate)].id) {
                previous_indices[static_cast<std::size_t>(index)] = candidate;
                break;
            }
        }
    }
    for (std::int32_t index = 0; index < next.layer_count; ++index) {
        auto const source = previous_indices[static_cast<std::size_t>(index)];
        if (source == index) {
            continue;
        }
        auto const bit = static_cast<std::uint8_t>(1u << index);
        for (std::size_t vertex = 0; vertex != next.vertices.size(); ++vertex) {
            auto& target = next.vertices[vertex];
            auto intensity = 0u;
            auto manual = false;
            if (source != -1) {
                auto const& original = previous.vertices[vertex];
                intensity = (original.layer_weights >> (source * 4)) & 0xfu;
                manual = (original.manual_layer_flags >> source & 1u) != 0;
            }
            auto current = target.layer_weights;
            target.store_layer_weight(current, intensity, static_cast<std::uint32_t>(index) * 4);
            target.manual_layer_flags = static_cast<std::uint8_t>(manual ? target.manual_layer_flags | bit : target.manual_layer_flags & ~bit);
        }
    }
    return engine::IntrusivePointer<NLCommand>{new TerrainSettingsCommand(park, next, previous)};
}

bool TerrainSettingsCommand::execute(engine::JobState* job_state) {
    apply(job_state, &next);
    return true;
}

void TerrainSettingsCommand::undo(engine::JobState* job_state) {
    apply(job_state, &previous);
}

void TerrainSettingsCommand::apply(engine::JobState* job_state, TerrainSettings const* settings) {
    auto* const terrain = park->terrain.get();
    if (terrain == nullptr) {
        return;
    }
    WaitCursorScope const cursor{engine::gui::is_initialized()};
    auto const detached = park->detach_coasters_from_terrain(job_state);
    for (std::int32_t index = 0; index != 8; ++index) {
        terrain->set_layer(index, settings->layers[static_cast<std::size_t>(index)]);
    }
    terrain->finish(settings->layer_count);
    assign_water_texture_settings(terrain->water, settings->water);
    auto const vertex_count = settings->vertices.size();
    ASSERT(static_cast<std::int64_t>(terrain->vertex_count) == static_cast<std::int64_t>(vertex_count));
    for (std::size_t index = 0; index < vertex_count; ++index) {
        terrain->vertices[index].layer_weights = settings->vertices[index].layer_weights;
        terrain->vertices[index].manual_layer_flags = settings->vertices[index].manual_layer_flags;
    }
    terrain->update_changed_vertices(*job_state, false, false, true, true);
    park->attach_coasters_to_terrain(job_state, detached);
    engine::show_job_messages(job_state, job_message_level);
    park->changes |= ParkChange::terrain_settings;
}
}
