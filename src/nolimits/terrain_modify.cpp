#include "nolimits/terrain_edit_record.hpp"

#include "engine/allege.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "engine/standard_mesh.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/terrain_vertex.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <numeric>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint8_t VERTEX_SELECTED = 0x1;
constexpr std::uint8_t VERTEX_HEIGHT_CHANGED = 0x2;
constexpr std::uint8_t VERTEX_LAYERS_CHANGED = 0x4;
constexpr std::uint8_t VERTEX_AUTOMATIC_LAYERS = 0x8;
constexpr std::uint8_t VERTEX_SOFT_SELECTED = 0x20;
constexpr std::uint8_t VERTEX_RECORDED = 0x40;
constexpr std::uint8_t CLEAR_SELECTION_KEEP_RECORDED = 0xc1;
constexpr std::uint8_t CLEAR_SELECTION_RESET_RECORDED = 0x81;
constexpr std::uint8_t FINISH_KEEP_RECORDED = 0xe1;
constexpr std::uint8_t FINISH_RESET_RECORDED = 0xa1;
constexpr std::uint8_t VERTEX_HALF_RESOLUTION_CHANGED = 0x10;
constexpr std::uint8_t CHANGED_VERTICES_KEEP_MASK = 0xa1;
constexpr std::uint64_t CHANGED_VERTICES_STEP_TOTAL = 10;
constexpr std::uint64_t changed_vertices_flag_step = 8;
constexpr std::uint8_t tile_vertices_dirty = 0x1;
constexpr std::uint8_t tile_buffers_dirty = 0x2;
constexpr std::uint8_t TILE_HALF_RESOLUTION = 0x8;
constexpr std::uint8_t TILE_INTERPOLATION_DIRTY = 0x10;
constexpr std::int32_t MAXIMUM_LAYER_INDEX = 7;
constexpr std::int32_t MAXIMUM_LAYER_WEIGHT = 15;
constexpr std::int32_t HEIGHT_BIAS = 0x1fff;
constexpr std::int32_t STORED_HEIGHT_OVERFLOW = 0xffff;
constexpr auto UPPER_HEIGHT_LIMIT = 500.0f;
constexpr auto LOWER_HEIGHT_LIMIT = -50.0f;
constexpr auto LAYER_WEIGHT_SCALE = 15.0f;
constexpr auto FULL_WEIGHT = 1.0f;
constexpr auto NO_WEIGHT = 0.0f;

}

std::int32_t Terrain::stored_height(float height) {
    auto limited = height;
    if (height > UPPER_HEIGHT_LIMIT) {
        limited = UPPER_HEIGHT_LIMIT;
    } else if (height < LOWER_HEIGHT_LIMIT) {
        limited = LOWER_HEIGHT_LIMIT;
    } else {
        if (height >= 1792.0f) {
            return STORED_HEIGHT_OVERFLOW;
        }
        if (height <= -255.96875f) {
            return 0;
        }
    }
    auto const scaled = static_cast<double>(limited) * 32.0;
    auto const rounding = scaled >= 0.0 ? 0.5 : -0x1.ffffffffffffcp-2;
    auto const rounded = static_cast<std::int32_t>(scaled + rounding);
    if (rounded > 0xe000) {
        return STORED_HEIGHT_OVERFLOW;
    }
    if (rounded < -HEIGHT_BIAS) {
        return 0;
    }
    return rounded + HEIGHT_BIAS;
}

namespace {

void remember_vertex(TerrainEditRecord* record, TerrainVertex& vertex, std::int32_t x, std::int32_t z) {
    if (record == nullptr || (vertex.flags & VERTEX_RECORDED) != 0) {
        return;
    }
    vertex.flags = static_cast<std::uint8_t>(vertex.flags | VERTEX_RECORDED);
    TerrainGridIndex const index = {.x = x, .z = z};
    record->add_previous(&index, &vertex);
}

}

struct FlaggedVertices {
    std::int32_t count = 0;
    std::int32_t first = -1;
};

struct SelectionBounds {
    bool found = false;
    std::int32_t first_x = 0;
    std::int32_t first_z = 0;
    std::int32_t last_x = 0;
    std::int32_t last_z = 0;
};

FlaggedVertices Terrain::count_flagged_vertices(std::uint8_t mask) const {
    auto const first = first_flagged_vertex(mask);
    if (first == -1) {
        return {};
    }
    std::int32_t count = 0;
    auto index = first;
    do {
        ++count;
        index = next_flagged_vertex(index, mask);
    } while (index != -1);
    return {.count = count, .first = first};
}

SelectionBounds Terrain::measure_selection() {
    SelectionBounds bounds = {.first_x = vertex_count_x, .first_z = vertex_count_z, .last_x = -1, .last_z = -1};
    for (std::int32_t z = 0; z < vertex_count_z; ++z) {
        for (std::int32_t x = 0; x < vertex_count_x; ++x) {
            if ((vertices[vertex_count_z * x + z].flags & VERTEX_SELECTED) == 0) {
                continue;
            }
            bounds.first_x = x < bounds.first_x ? x : bounds.first_x;
            bounds.last_x = x > bounds.last_x ? x : bounds.last_x;
            bounds.first_z = z < bounds.first_z ? z : bounds.first_z;
            bounds.found = true;
            bounds.last_z = z > bounds.last_z ? z : bounds.last_z;
        }
    }
    return bounds;
}

void Terrain::apply_selection_bounds(SelectionBounds const& bounds, std::int32_t influence_size) {
    selection_rect = {.x = bounds.first_x,
                              .y = bounds.first_z,
                              .width = bounds.last_x - bounds.first_x + 1,
                              .height = bounds.last_z - bounds.first_z + 1};
    extend_soft_selection(bounds.first_x, bounds.first_z, bounds.last_x, bounds.last_z, influence_size);
}

float Terrain::modify_weight(std::int32_t x, std::int32_t z, std::int32_t influence_size) const {
    auto const flags = vertices[vertex_count_z * x + z].flags;
    if ((flags & VERTEX_SELECTED) != 0) {
        return FULL_WEIGHT;
    }
    auto const reach = influence_size;
    if (reach < 2 || (flags & VERTEX_SOFT_SELECTED) == 0 || selection_rect.width == 0 || selection_rect.height == 0) {
        return NO_WEIGHT;
    }
    auto const half = static_cast<std::int32_t>(static_cast<std::uint32_t>(reach) >> 1);
    auto const first_x = clamped_index(x - half, vertex_count_x - 1);
    auto const first_z = clamped_index(z - half, vertex_count_z - 1);
    engine::gui::Rect const window = {.x = first_x, .y = first_z, .width = reach + 1, .height = reach + 1};
    if (!selection_rect.intersects(window)) {
        return NO_WEIGHT;
    }
    auto const last_x = clamped_index(half + x, vertex_count_x - 1);
    auto const last_z = clamped_index(half + z, vertex_count_z - 1);
    if (first_z > last_z || first_x > last_x) {
        return NO_WEIGHT;
    }
    auto const radius = static_cast<float>(half + 1);
    auto nearest = FULL_WEIGHT;
    for (auto column = first_z; column <= last_z; ++column) {
        auto const column_distance = static_cast<float>(std::abs(column - z)) / radius;
        auto const column_squared = column_distance * column_distance;
        for (auto row = first_x; row <= last_x; ++row) {
            if ((vertices[vertex_count_z * row + column].flags & VERTEX_SELECTED) == 0) {
                continue;
            }
            auto const row_distance = static_cast<float>(std::abs(row - x)) / radius;
            auto const distance = std::sqrt(row_distance * row_distance + column_squared);
            nearest = distance < nearest ? distance : nearest;
        }
    }
    if (nearest == FULL_WEIGHT) {
        return NO_WEIGHT;
    }
    return engine::Spline::interpolate_hermite<float>(nearest, FULL_WEIGHT, NO_WEIGHT, NO_WEIGHT, NO_WEIGHT);
}

void Terrain::set_vertex_height(TerrainEditRecord* record, float height, std::int32_t x, std::int32_t z, bool relative) {
    auto& vertex = vertices[vertex_count_z * x + z];
    auto const current = terrain_height_from_stored(vertex.height);
    auto target = relative ? height + current : height;
    if (target > UPPER_HEIGHT_LIMIT) {
        target = UPPER_HEIGHT_LIMIT;
    } else if (!(target >= LOWER_HEIGHT_LIMIT)) {
        target = LOWER_HEIGHT_LIMIT;
    }
    if (target == current) {
        return;
    }
    remember_vertex(record, vertex, x, z);
    vertex.store_height(static_cast<std::uint16_t>(stored_height(target)));
    if (automatic_painting) {
        vertex.flags = static_cast<std::uint8_t>(vertex.flags | VERTEX_AUTOMATIC_LAYERS);
    }
    mark_vertex_dirty(x, z, true, false);
}

void Terrain::request_autopaint(TerrainEditRecord* record, std::int32_t x, std::int32_t z, bool clear_manual_layers) {
    auto& vertex = vertices[vertex_count_z * x + z];
    remember_vertex(record, vertex, x, z);
    vertex.flags = static_cast<std::uint8_t>(vertex.flags | VERTEX_AUTOMATIC_LAYERS);
    if (clear_manual_layers) {
        vertex.manual_layer_flags = 0;
    }
}

void Terrain::smooth_vertices(TerrainEditRecord* record, bool all, bool soft_selection) {
    std::vector<std::int32_t> indices;
    if (all) {
        indices.resize(static_cast<std::size_t>(vertex_count));
        std::iota(indices.begin(), indices.end(), 0);
    } else if (soft_selection) {
        for (auto index = next_flagged_vertex(-1, VERTEX_SOFT_SELECTED); index != -1; index = next_flagged_vertex(index, VERTEX_SOFT_SELECTED)) {
            indices.push_back(index);
        }
    } else {
        for (auto index = next_flagged_vertex(-1, VERTEX_SELECTED); index != -1; index = next_flagged_vertex(index, VERTEX_SELECTED)) {
            indices.push_back(index);
        }
        for (auto index = next_flagged_vertex(-1, VERTEX_SOFT_SELECTED); index != -1; index = next_flagged_vertex(index, VERTEX_SOFT_SELECTED)) {
            if ((vertices[index].flags & VERTEX_SELECTED) == 0) {
                indices.push_back(index);
            }
        }
    }
    if (indices.empty()) {
        return;
    }
    std::vector<float> heights(indices.size());
    for (std::size_t position = 0; position != indices.size(); ++position) {
        auto const x = indices[position] / vertex_count_z;
        auto const z = indices[position] - x * vertex_count_z;
        auto const current = x * vertex_count_z + z;
        auto const center = terrain_height_from_stored(vertices[current].height);
        auto lower_x = center;
        if (x - 1 >= 0) {
            lower_x = terrain_height_from_stored(vertices[vertex_count_z * (x - 1) + z].height);
        }
        auto upper_x = center;
        if (x < vertex_count_x - 1) {
            upper_x = terrain_height_from_stored(vertices[vertex_count_z * x + vertex_count_z + z].height);
        }
        auto lower_z = center;
        if (z >= 1) {
            lower_z = terrain_height_from_stored(vertices[current - 1].height);
        }
        auto upper_z = center;
        if (z < vertex_count_z - 1) {
            upper_z = terrain_height_from_stored(vertices[current + 1].height);
        }
        auto center_weight = 0.5f;
        auto neighbor_weight = 0.125f;
        if (!all && !soft_selection && (vertices[current].flags & (VERTEX_SELECTED | VERTEX_SOFT_SELECTED)) == VERTEX_SOFT_SELECTED) {
            auto const weight = modify_weight(x, z, modify_influence_size);
            if (weight < 1.0f) {
                center_weight = (1.0f - weight) + weight * 0.5f;
                neighbor_weight = (1.0f - center_weight) * 0.25f;
            }
        }
        auto const neighbors = ((lower_x + upper_x) + lower_z) + upper_z;
        heights[position] = center_weight * center + neighbors * neighbor_weight;
    }
    for (std::size_t position = 0; position != indices.size(); ++position) {
        auto const x = indices[position] / vertex_count_z;
        auto const z = indices[position] - x * vertex_count_z;
        set_vertex_height(record, heights[position], x, z, false);
    }
}

void Terrain::average_vertices(TerrainEditRecord* record, bool all) {
    std::int32_t count = 0;
    std::int32_t index = -1;
    if (all) {
        if (vertex_count < 1) {
            return;
        }
        count = vertex_count;
    } else {
        auto const flagged = count_flagged_vertices(VERTEX_SELECTED);
        if (flagged.count == 0) {
            return;
        }
        count = flagged.count;
        index = flagged.first;
    }
    double sum = 0.0;
    for (std::int32_t position = 0; position != count; ++position) {
        auto const current = all ? position : index;
        sum = sum + static_cast<double>(terrain_height_from_stored(vertices[current].height));
        if (!all) {
            index = next_flagged_vertex(index, VERTEX_SELECTED);
        }
    }
    auto const average = static_cast<float>(sum / static_cast<double>(count));
    if (!all) {
        index = first_flagged_vertex(VERTEX_SELECTED);
    }
    for (std::int32_t position = 0; position != count; ++position) {
        auto const current = all ? position : index;
        auto const x = current / vertex_count_z;
        auto const z = current - x * vertex_count_z;
        set_vertex_height(record, average, x, z, false);
        if (!all) {
            index = next_flagged_vertex(index, VERTEX_SELECTED);
        }
    }
}

void Terrain::modify_heights(TerrainEditRecord* record, std::int32_t amount, bool smooth_result, bool limit_to_extremes) {
    ASSERT(modify_influence_size > 0);
    auto const delta = static_cast<float>(static_cast<double>(-amount) * 0.03125);
    if (limit_to_extremes) {
        if (vertex_count_z < 1 || vertex_count_x < 1) {
            return;
        }
        auto lowest = FLT_MAX;
        auto highest = -FLT_MAX;
        for (std::int32_t z = 0; z < vertex_count_z; ++z) {
            for (std::int32_t x = 0; x < vertex_count_x; ++x) {
                auto const flags = vertices[vertex_count_z * x + z].flags;
                if ((flags & VERTEX_SELECTED) == 0) {
                    if ((flags & VERTEX_SOFT_SELECTED) == 0) {
                        continue;
                    }
                    if (!(modify_weight(x, z, modify_influence_size) > NO_WEIGHT)) {
                        continue;
                    }
                }
                auto const current = terrain_height_from_stored(vertices[vertex_count_z * x + z].height);
                highest = highest < current ? current : highest;
                lowest = lowest > current ? current : lowest;
            }
        }
        for (std::int32_t z = 0; z < vertex_count_z; ++z) {
            for (std::int32_t x = 0; x < vertex_count_x; ++x) {
                auto const flags = vertices[vertex_count_z * x + z].flags;
                if ((flags & VERTEX_SELECTED) == 0) {
                    if ((flags & VERTEX_SOFT_SELECTED) == 0) {
                        continue;
                    }
                    if (!(modify_weight(x, z, modify_influence_size) > NO_WEIGHT)) {
                        continue;
                    }
                }
                auto& vertex = vertices[vertex_count_z * x + z];
                auto const original = terrain_height_from_stored(vertex.height);
                auto const above_highest = original - highest;
                auto const exceeds_highest = above_highest > delta;
                auto const above_lowest = original - lowest;
                auto const below_lowest = above_lowest < delta;
                auto const raising = delta > NO_WEIGHT;
                auto const reference = raising ? above_lowest : above_highest;
                auto const limited = raising ? below_lowest : exceeds_highest;
                auto const adjustment = limited ? delta - reference : NO_WEIGHT;
                remember_vertex(record, vertex, x, z);
                auto const current = terrain_height_from_stored(vertex.height);
                vertex.store_height(static_cast<std::uint16_t>(stored_height(adjustment + current)));
                if (automatic_painting) {
                    vertex.flags = static_cast<std::uint8_t>(vertex.flags | VERTEX_AUTOMATIC_LAYERS);
                }
                mark_vertex_dirty(x, z, true, false);
            }
        }
        return;
    }
    if (vertex_count_z >= 1 && vertex_count_x >= 1) {
        for (std::int32_t z = 0; z < vertex_count_z; ++z) {
            for (std::int32_t x = 0; x < vertex_count_x; ++x) {
                auto weight = FULL_WEIGHT;
                auto const flags = vertices[vertex_count_z * x + z].flags;
                if ((flags & VERTEX_SELECTED) == 0) {
                    if ((flags & VERTEX_SOFT_SELECTED) == 0) {
                        continue;
                    }
                    weight = modify_weight(x, z, modify_influence_size);
                    if (!(weight > NO_WEIGHT)) {
                        continue;
                    }
                }
                auto& vertex = vertices[vertex_count_z * x + z];
                remember_vertex(record, vertex, x, z);
                auto const weighted = weight * delta;
                auto const current = terrain_height_from_stored(vertex.height);
                vertex.store_height(static_cast<std::uint16_t>(stored_height(weighted + current)));
                if (automatic_painting) {
                    vertex.flags = static_cast<std::uint8_t>(vertex.flags | VERTEX_AUTOMATIC_LAYERS);
                }
                mark_vertex_dirty(x, z, true, false);
            }
        }
    }
    if (smooth_result) {
        smooth_vertices(record, false, true);
    }
}

void Terrain::set_layer_weight(TerrainEditRecord* record, std::int32_t layer, std::int32_t x, std::int32_t z, float value, bool absolute) {
    if (layer < 0 || layer > MAXIMUM_LAYER_INDEX || layer > layer_count) {
        return;
    }
    auto& vertex = vertices[vertex_count_z * x + z];
    auto const intensity_at = [&vertex](std::int32_t index) {
        return static_cast<std::int32_t>((vertex.layer_weights >> (index * 4)) & 0xf);
    };
    auto const store_intensity = [&vertex](std::int32_t index, std::int32_t intensity) {
        auto current = vertex.layer_weights;
        vertex.store_layer_weight(current, static_cast<std::uint32_t>(intensity), static_cast<std::uint32_t>(index) * 4);
    };
    auto const is_manual = [&vertex](std::int32_t index) { return (vertex.manual_layer_flags >> index & 1u) != 0; };
    auto const set_manual = [&vertex](std::int32_t index, bool manual) {
        auto const bit = static_cast<std::uint8_t>(1u << index);
        vertex.manual_layer_flags = static_cast<std::uint8_t>(manual ? vertex.manual_layer_flags | bit : vertex.manual_layer_flags & ~bit);
    };
    auto const current = intensity_at(layer);
    auto const setting = absolute && value >= 0.0f;
    auto const target = setting ? value * LAYER_WEIGHT_SCALE : value * LAYER_WEIGHT_SCALE + static_cast<float>(current);
    auto intensity = std::clamp(engine::round_to_integer(target), 0, MAXIMUM_LAYER_WEIGHT);
    if (setting && intensity < current) {
        intensity = current;
    }
    auto const manual = (value >= 0.0f || layer != 0) && intensity != 0;
    if (manual ? value > 0.0f && !is_manual(layer) : is_manual(layer)) {
        remember_vertex(record, vertex, x, z);
        set_manual(layer, manual);
    }
    auto remaining = intensity - current;
    if (remaining == 0) {
        return;
    }
    remember_vertex(record, vertex, x, z);
    auto const count = layer_count;
    auto const balance = [&](bool include_manual) {
        auto changed = true;
        while (remaining != 0 && changed) {
            changed = false;
            for (std::int32_t other = 0; other < count && remaining != 0; ++other) {
                if (other == layer || (!include_manual && is_manual(other))) {
                    continue;
                }
                auto const other_intensity = intensity_at(other);
                if (other_intensity == 0 || (remaining < 0 && other_intensity == MAXIMUM_LAYER_WEIGHT)) {
                    continue;
                }
                auto const adjusted = remaining > 0 ? other_intensity - 1 : other_intensity + 1;
                if (adjusted == 0) {
                    set_manual(other, false);
                }
                store_intensity(other, adjusted);
                remaining += remaining > 0 ? -1 : 1;
                changed = true;
            }
        }
    };
    if (count != 0) {
        balance(false);
        balance(true);
    }
    if (remaining != 0 || count == 0) {
        for (std::int32_t other = 0; other < count; ++other) {
            ASSERT(other == layer || intensity_at(other) == 0);
        }
        auto other_autopaint = false;
        for (std::int32_t other = 0; other < count; ++other) {
            other_autopaint = other_autopaint || (other != layer && texture_layers[static_cast<std::size_t>(other)].autopaint_enabled);
        }
        if (other_autopaint) {
            vertex.flags = static_cast<std::uint8_t>(vertex.flags | VERTEX_AUTOMATIC_LAYERS);
        } else if (layer == 0) {
            intensity = MAXIMUM_LAYER_WEIGHT;
        } else {
            if (intensity == MAXIMUM_LAYER_WEIGHT) {
                set_manual(0, false);
            }
            store_intensity(0, MAXIMUM_LAYER_WEIGHT - intensity);
        }
    }
    if (intensity == 0) {
        set_manual(layer, false);
    }
    store_intensity(layer, intensity);
    mark_vertex_dirty(x, z, false, true);
}

void Terrain::mark_vertex_dirty(std::int32_t x, std::int32_t z, bool geometry, bool layers) {
    if (!geometry && !layers) {
        return;
    }
    std::int32_t end = 1;
    if (geometry) {
        engine::gui::Rect const incoming = {.x = x, .y = z, .width = 1, .height = 1};
        if (dirty_rect.width != 0) {
            dirty_rect = dirty_rect.united(incoming);
        } else {
            dirty_rect = incoming;
        }
        end = 2;
    }
    auto const start = geometry ? -1 : 0;
    for (auto offset_x = start; offset_x != end; ++offset_x) {
        auto const vertex_x = offset_x + x;
        if (vertex_x < 0 || vertex_x >= vertex_count_x) {
            continue;
        }
        for (auto offset_z = start; offset_z != end; ++offset_z) {
            auto const vertex_z = z + offset_z;
            if (vertex_z < 0 || vertex_z >= vertex_count_z) {
                continue;
            }
            std::array<TerrainTile*, 4> containing_tiles;
            std::array<std::int32_t, 4> vertex_indices;
            tiles_of_vertex(vertex_x, vertex_z, containing_tiles, vertex_indices);
            auto const center = (offset_x | offset_z) == 0;
            for (auto* tile : containing_tiles) {
                if (tile == nullptr) {
                    break;
                }
                auto const tile_flags = tile->resolution_flags;
                if (!center) {
                    if (geometry) {
                        auto const interpolation = static_cast<std::uint8_t>((tile_flags << 1) & TILE_INTERPOLATION_DIRTY);
                        tile->resolution_flags = static_cast<std::uint8_t>(interpolation | tile_flags | tile_vertices_dirty);
                    } else if ((tile_flags & TILE_HALF_RESOLUTION) != 0) {
                        tile->resolution_flags = static_cast<std::uint8_t>(tile_flags | TILE_INTERPOLATION_DIRTY);
                    }
                    continue;
                }
                if ((tile_flags & TILE_HALF_RESOLUTION) == 0 && !geometry && !layers) {
                    continue;
                }
                auto const inherited = static_cast<std::uint8_t>((geometry ? 1 : 0) | ((tile_flags & TILE_HALF_RESOLUTION) << 1));
                auto const combined = static_cast<std::uint8_t>(inherited | tile_flags);
                tile->resolution_flags = layers ? static_cast<std::uint8_t>(combined | tile_buffers_dirty) : combined;
                if (geometry) {
                    tile->collision_geometry->invalidate(engine::MeshInvalidationFlag::geometry);
                }
            }
        }
    }
}

void Terrain::begin_modification(std::int32_t influence_size, TerrainEditRecord*, bool reset_recorded) {
    modify_influence_size = std::max(influence_size, 1);
    ASSERT(modify_influence_size > 0);
    dirty_rect = {};
    auto const keep_mask = reset_recorded ? CLEAR_SELECTION_RESET_RECORDED : CLEAR_SELECTION_KEEP_RECORDED;
    for (std::int32_t index = 0; index < vertex_count; ++index) {
        vertices[index].flags = static_cast<std::uint8_t>(vertices[index].flags & keep_mask);
    }
    selection_rect = {};
    if (vertex_count_z < 1 || vertex_count_x < 1) {
        return;
    }
    auto const bounds = measure_selection();
    if (!bounds.found) {
        return;
    }
    apply_selection_bounds(bounds, modify_influence_size);
}

void Terrain::extend_soft_selection(std::int32_t first_x, std::int32_t first_z, std::int32_t last_x, std::int32_t last_z,
                                    std::int32_t influence_size) {
    auto const reach = influence_size;
    auto const empty = last_z < first_z || last_x < first_x;
    if (!empty) {
        for (auto z = first_z; z != last_z + 1; ++z) {
            for (auto x = first_x; x <= last_x; ++x) {
                auto& flags = vertices[vertex_count_z * x + z].flags;
                flags = static_cast<std::uint8_t>(flags & ~VERTEX_SOFT_SELECTED);
            }
        }
    }
    auto const half = reach / 2;
    auto const lower_x = clamped_index(first_x - half, vertex_count_x - 1);
    auto const lower_z = clamped_index(first_z - half, vertex_count_z - 1);
    auto const upper_x = clamped_index(half + last_x, vertex_count_x - 1);
    auto const upper_z = clamped_index(half + last_z, vertex_count_z - 1);
    if (empty) {
        return;
    }
    auto const stride = vertex_count_z;
    for (auto z = first_z; z != last_z + 1; ++z) {
        auto const raw_lower_z = z - half;
        auto const bounded_lower_z = raw_lower_z < upper_z ? raw_lower_z : upper_z;
        auto const window_first_z = raw_lower_z > lower_z ? bounded_lower_z : lower_z;
        auto const raw_upper_z = z + half;
        auto const bounded_upper_z = raw_upper_z < upper_z ? raw_upper_z : upper_z;
        auto const window_last_z = raw_upper_z > lower_z ? bounded_upper_z : lower_z;
        if (window_first_z > window_last_z) {
            continue;
        }
        for (auto x = first_x; x != last_x + 1; ++x) {
            if ((vertices[stride * x + z].flags & VERTEX_SELECTED) == 0) {
                continue;
            }
            auto const raw_lower_x = x - half;
            auto const bounded_lower_x = raw_lower_x < upper_x ? raw_lower_x : upper_x;
            auto const window_first_x = raw_lower_x > lower_x ? bounded_lower_x : lower_x;
            auto const raw_upper_x = x + half;
            auto const bounded_upper_x = raw_upper_x < upper_x ? raw_upper_x : upper_x;
            auto const window_last_x = raw_upper_x > lower_x ? bounded_upper_x : lower_x;
            if (window_first_x > window_last_x) {
                continue;
            }
            for (auto window_z = window_first_z; window_z != window_last_z + 1; ++window_z) {
                for (auto window_x = window_first_x; window_x <= window_last_x; ++window_x) {
                    auto& flags = vertices[stride * window_x + window_z].flags;
                    if ((flags & VERTEX_SELECTED) == 0) {
                        flags = static_cast<std::uint8_t>(flags | VERTEX_SOFT_SELECTED);
                    }
                }
            }
        }
    }
}

void Terrain::update_changed_vertices(engine::JobState& job, bool flag_eight, bool flag_two, bool flag_sixteen, bool flag_four) {
    auto step = job.begin_progress_step(CHANGED_VERTICES_STEP_TOTAL);
    step.set(changed_vertices_flag_step, nullptr);
    std::uint8_t flags = flag_two ? VERTEX_HEIGHT_CHANGED : 0;
    flags = flag_four ? static_cast<std::uint8_t>(flags | VERTEX_LAYERS_CHANGED) : flags;
    flags = flag_eight ? static_cast<std::uint8_t>(flags | VERTEX_AUTOMATIC_LAYERS) : flags;
    flags = flag_sixteen ? static_cast<std::uint8_t>(flags | VERTEX_HALF_RESOLUTION_CHANGED) : flags;
    if (flags != 0 && vertex_count != 0) {
        for (std::int64_t index = 0; index != vertex_count; ++index) {
            vertices[index].flags = static_cast<std::uint8_t>(vertices[index].flags | flags);
        }
    }
    interpolate_half_resolution_vertices();
    process_changed_vertices();
    load_layer_foot_step_sounds();
    auto const tile_count = static_cast<std::uint64_t>(tiles.size());
    {
        auto tiles_step = job.begin_progress_step(tile_count);
        for (std::uint64_t index = 0; index != tile_count; ++index) {
            tiles_step.set(1, nullptr);
            auto& tile = *tiles[index];
            tile.resolution_flags = static_cast<std::uint8_t>(tile.resolution_flags & ~tile_buffers_dirty);
            tile.assign_layer_channels();
            tile.collision_geometry->invalidate(engine::MeshInvalidationFlag::geometry);
            tile.rebuild_vertex_buffers(job, true);
        }
    }
    if (has_flag(state_flags, TerrainState::normal_maps_dirty)) {
        dirty_min_x = 0;
        dirty_min_z = 0;
        dirty_max_x = vertex_count_x;
        dirty_max_z = vertex_count_z;
        update_maps(true);
        state_flags &= ~TerrainState::normal_maps_dirty;
    }
    for (std::int64_t index = 0; index != vertex_count; ++index) {
        vertices[index].flags = static_cast<std::uint8_t>(vertices[index].flags & CHANGED_VERTICES_KEEP_MASK);
    }
    step.set(1, nullptr);
    if (flag_two || flag_sixteen) {
        apply_changes(job, flag_sixteen);
    }
    step.set(1, nullptr);
    reset_mesh_resources();
    create_water(job);
}

void Terrain::finish_modification(TerrainEditRecord* record, bool reset_recorded) {
    engine::JobState job;
    interpolate_half_resolution_vertices();
    process_changed_vertices();
    auto rebuilt = false;
    for (auto const& tile_pointer : tiles) {
        auto& tile = *tile_pointer;
        auto const old_flags = tile.resolution_flags;
        auto const geometry_changed = (old_flags & tile_vertices_dirty) != 0;
        auto const layers_changed = (old_flags & tile_buffers_dirty) != 0;
        if (!geometry_changed && !layers_changed) {
            continue;
        }
        tile.resolution_flags = static_cast<std::uint8_t>(old_flags & ~(tile_vertices_dirty | tile_buffers_dirty));
        if (layers_changed) {
            tile.assign_layer_channels();
            rebuilt = true;
        }
        tile.refresh_intersections(geometry_changed);
        tile.rebuild_vertex_buffers(job, layers_changed);
    }
    if (has_flag(state_flags, TerrainState::normal_maps_dirty)) {
        update_maps(true);
        state_flags &= ~TerrainState::normal_maps_dirty;
    }
    auto const keep_mask = reset_recorded ? FINISH_RESET_RECORDED : FINISH_KEEP_RECORDED;
    auto changed = rebuilt;
    for (std::int32_t index = 0; index < vertex_count; ++index) {
        auto& flags = vertices[index].flags;
        changed = changed || (flags & VERTEX_HEIGHT_CHANGED) != 0;
        flags = static_cast<std::uint8_t>(flags & keep_mask);
    }
    if (changed) {
        apply_changes(job, 0);
    }
    if (record != nullptr) {
        record->changed.reserve(record->previous.size());
        for (auto const& entry : record->previous) {
            auto const* const current = &vertices[vertex_count_z * entry.index.x + entry.index.z];
            record->add_changed(&entry.index, current);
        }
    }
    modify_influence_size = 0;
    dirty_rect = {};
}

void Terrain::update_selection_bounds(std::int32_t influence_size) {
    selection_rect = {};
    if (vertex_count_z < 1 || vertex_count_x < 1) {
        return;
    }
    for (std::int32_t index = 0; index < vertex_count; ++index) {
        vertices[index].flags = static_cast<std::uint8_t>(vertices[index].flags & ~VERTEX_SOFT_SELECTED);
    }
    auto const bounds = measure_selection();
    if (!bounds.found) {
        return;
    }
    apply_selection_bounds(bounds, influence_size);
}

std::int32_t Terrain::next_selected_vertex(std::int32_t after) const {
    return next_flagged_vertex(after, VERTEX_SELECTED);
}
}
