#include "nolimits/terrain_layer_values.hpp"

#include "engine/allege.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/file_path.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/compute_detail_levels_task.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/terrain_settings.hpp"
#include "nolimits/terrain_view_job.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
void TerrainLayerValues::convert_legacy_coverage_and_noise(float& coverage, float& noise) {
    noise = engine::unit_clamped(noise);
    coverage = engine::unit_clamped(coverage);
    if (!(noise > 0.0f)) {
        return;
    }
    auto const legacy_coverage = coverage;
    coverage = engine::unit_clamped(legacy_coverage + noise);
    noise = engine::unit_clamped(noise - legacy_coverage + coverage);
}

void TerrainLayerValues::reset_to_defaults() {
    name.assign("New Layer");
    description.clear();
    engine::FilePath texture("intern:data/textures/terrain/Grass.jpg");
    textures[0].assign_moved(texture);
    for (std::size_t index = 1; index != textures.size(); ++index) {
        textures[index].clear();
    }
    autoplant_object.clear();
    for (std::size_t index = 0; index != listed_paths.size(); ++index) {
        std::array<char, 0x100> buffer;
        std::snprintf(buffer.data(), buffer.size(), "intern:data/sounds/walk/grass%d.wav", static_cast<std::int32_t>(index + 1));
        listed_paths[index].set_text(buffer.data());
    }
    texture_repeats = {0.25f, 0.25f, 0.0f};
    detail_mask_repeats = 0.0f;
    height_trapezoid.points = {-50.0f, -50.0f, 1000.0f, 1000.0f};
    slope_trapezoid.points = {0.0f, 0.0f, 90.0f, 90.0f};
    strength_and_noise_strength = {1.0f, 0.0f};
    noise_scale = 1.0f;
    noise_contrast = 1.0f;
    noise_bias = 0.5f;
    height_map_scale = 2.2f;
    detail_fade_start = 100.0f;
    detail_fade_end = 1000.0f;
    autopaint_enabled = false;
    height_map_enabled = false;
    detail_mode = TerrainLayerDetailMode::multiply;
    detail_mask_texture.clear();
}

std::array<engine::FilePath*, 10> TerrainLayerValues::paths() {
    return {&textures[0],     &textures[1],    &textures[2],    &textures[3],    &autoplant_object,
            &detail_mask_texture, &listed_paths[0], &listed_paths[1], &listed_paths[2], &listed_paths[3]};
}

void TerrainLayerValues::assign(TerrainLayerValues const& source) {
    name = source.name;
    description = source.description;
    for (std::size_t texture = 0; texture != source.textures.size(); ++texture) {
        textures[texture].assign(source.textures[texture]);
    }
    autoplant_object.assign(source.autoplant_object);
    detail_mask_texture.assign(source.detail_mask_texture);
    for (std::size_t path = 0; path != source.listed_paths.size(); ++path) {
        listed_paths[path].assign(source.listed_paths[path]);
    }
    assign_values(source);
}

void TerrainLayerValues::assign_unique_id() {
    static std::atomic<std::uint32_t> last_id = 0;
    do {
        id = last_id.fetch_add(1) + 1;
    } while (id == 0);
}

void TerrainLayerValues::assign_values(TerrainLayerValues const& source) {
    id = source.id;
    texture_repeats = source.texture_repeats;
    detail_mask_repeats = source.detail_mask_repeats;
    height_trapezoid = source.height_trapezoid;
    slope_trapezoid = source.slope_trapezoid;
    strength_and_noise_strength = source.strength_and_noise_strength;
    noise_scale = source.noise_scale;
    noise_contrast = source.noise_contrast;
    noise_bias = source.noise_bias;
    height_map_scale = source.height_map_scale;
    detail_fade_start = source.detail_fade_start;
    detail_fade_end = source.detail_fade_end;
    autopaint_enabled = source.autopaint_enabled;
    height_map_enabled = source.height_map_enabled;
    detail_mode = source.detail_mode;
}

TerrainLayerValues* TerrainLayerValues::assign_moved(TerrainLayerValues& other) {
    name = std::move(other.name);
    description = std::move(other.description);
    for (std::size_t texture = 0; texture != other.textures.size(); ++texture) {
        textures[texture].assign_moved(other.textures[texture]);
    }
    autoplant_object.assign_moved(other.autoplant_object);
    detail_mask_texture.assign_moved(other.detail_mask_texture);
    for (std::size_t path = 0; path != other.listed_paths.size(); ++path) {
        listed_paths[path].assign_moved(other.listed_paths[path]);
    }
    assign_values(other);
    return this;
}
}
