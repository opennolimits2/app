#include "nolimits/commands/add_path_command.hpp"

#include "engine/allege.hpp"
#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/intersection.hpp"
#include "engine/vertex.hpp"
#include "nolimits/park.hpp"
#include "nolimits/path_outlines.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/terrain_edit_record.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
engine::IntrusivePointer<NLCommand> AddPathCommand::create(Park* owner, PathData const* new_data) {
    if (new_data->end_mode) {
        auto const difference_x = new_data->positions[3] - new_data->positions[0];
        auto const difference_z = new_data->positions[5] - new_data->positions[2];
        double squared = 0.0;
        squared = difference_x * difference_x + squared;
        squared = difference_z * difference_z + squared;
        if (std::sqrt(squared) < 0.001) {
            return {};
        }
    }
    return engine::IntrusivePointer<NLCommand>{new AddPathCommand(owner, new_data)};
}

AddPathCommand::AddPathCommand(Park* owner, PathData const* new_data) : ParkCommandWithIndex(owner), data(*new_data) {
    set_name("Add Path");
}

AddPathCommand::~AddPathCommand() = default;

bool AddPathCommand::execute(engine::JobState* job_state) {
    auto* const paths = park->path_collection();
    auto const path_object_count = paths->entries.size();
    path_index = static_cast<std::int32_t>(path_object_count);
    ASSERT(path_object_count < std::size_t(INT32_MAX - 1));
    paths->add_path_entry(job_state, path_index, &data);
    park->changes |= ParkChange::paths;
    if (!data.adjust_terrain) {
        return true;
    }
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(path_index));
    ASSERT_VECTOR_INDEX(index, paths->entries.size());
    auto* const terrain = park->terrain.get();
    if (terrain == nullptr) {
        return true;
    }
    auto& entry = paths->entries[index];
    auto const half_width = data.width * 0.5f;
    terrain_record = std::make_unique<TerrainEditRecord>();
    terrain->begin_modification(0, terrain_record.get(), true);
    auto const vertex_count_x = terrain->vertex_count_x;
    auto const vertex_count_z = terrain->vertex_count_z;
    if (vertex_count_z >= 1 && vertex_count_x >= 1) {
        auto const margin = static_cast<float>(terrain->vertex_spacing * 0x1.6a09e6p0);
        auto const neighbor_limit = half_width + margin;
        for (std::int32_t z = 0; z != vertex_count_z; ++z) {
            for (std::int32_t x = 0; x != vertex_count_x; ++x) {
                auto const cell = vertex_count_z * x + z;
                auto const covered = paths->covered_cell_counts.contains(cell);
                engine::Vertex vertex;
                terrain->terrain_vertex(x, z, vertex, true);
                auto const vertex_height = vertex.position.y;
                auto const point = engine::Vector3<float>{.x = vertex.position.x, .y = 0, .z = vertex.position.z};
                auto const hit = entry.centre_line_hit(point, margin);
                if (!hit) {
                    continue;
                }
                auto const distance = std::sqrt(hit->squared_distance);
                if (!(distance <= half_width)) {
                    if (!(distance <= neighbor_limit)) {
                        continue;
                    }
                    auto all_clear = true;
                    for (auto neighbor_z = z - 1; neighbor_z != z + 2; ++neighbor_z) {
                        if (neighbor_z < 0 || neighbor_z >= vertex_count_z) {
                            continue;
                        }
                        for (auto neighbor_x = x - 1; neighbor_x != x + 2; ++neighbor_x) {
                            if (neighbor_x < 0 || neighbor_x >= vertex_count_x) {
                                continue;
                            }
                            if (neighbor_x != x && neighbor_z != z) {
                                auto const flipped = terrain->diagonal_flip(std::min(neighbor_x, x), std::min(neighbor_z, z));
                                auto const same_diagonal =
                                    (neighbor_z + 1 == z && neighbor_x + 1 == x) || (neighbor_x == x + 1 && neighbor_z == z + 1);
                                if (same_diagonal ? flipped != 1 : flipped != 0) {
                                    continue;
                                }
                            }
                            engine::Vertex neighbor;
                            terrain->terrain_vertex(neighbor_x, neighbor_z, neighbor, true);
                            auto const neighbor_point = engine::Vector3<float>{.x = neighbor.position.x, .y = 0, .z = neighbor.position.z};
                            auto const neighbor_hit = entry.centre_line_hit(neighbor_point, margin);
                            if (!neighbor_hit) {
                                continue;
                            }
                            auto const neighbor_distance = std::sqrt(neighbor_hit->squared_distance);
                            all_clear = all_clear && !(neighbor_distance <= half_width);
                        }
                    }
                    if (all_clear) {
                        continue;
                    }
                }
                if (!covered || hit->height < vertex_height) {
                    terrain->set_vertex_height(terrain_record.get(), hit->height, x, z, false);
                }
                ++paths->covered_cell_counts[cell];
                entry.terrain_cell_indices.push_back(cell);
            }
        }
    }
    auto const changed_region = terrain->dirty_rect;
    terrain->finish_modification(terrain_record.get(), true);
    if (terrain_record->previous.empty()) {
        terrain_record.reset();
        return true;
    }
    park->add_changed_terrain_rect(&changed_region);
    park->changes |= ParkChange::terrain_edited;
    return true;
}

void AddPathCommand::undo(engine::JobState*) {
    park->path_collection()->delete_path_entry(path_index);
    park->changes |= ParkChange::paths;
    if (terrain_record == nullptr) {
        return;
    }
    auto* const terrain = park->terrain.get();
    if (terrain == nullptr) {
        terrain_record.reset();
        return;
    }
    terrain->begin_modification(0, nullptr, true);
    terrain->restore_previous_vertices(terrain_record.get());
    auto const changed_region = terrain->dirty_rect;
    terrain->finish_modification(nullptr, true);
    park->add_changed_terrain_rect(&changed_region);
    park->changes |= ParkChange::terrain_edited;
    terrain_record.reset();
}

std::int32_t AddPathCommand::inserted_element_index() const {
    return path_index;
}
}
