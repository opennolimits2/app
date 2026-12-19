#pragma once

#include "engine/file_path.hpp"
#include "nolimits/trapezoid_range.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
enum class TerrainLayerDetailMode {
    multiply,
    mask_and_fade,
};

struct TerrainLayerValues {
    std::string name;
    std::string description;
    std::array<engine::FilePath, 4> textures;
    engine::FilePath autoplant_object;
    engine::FilePath detail_mask_texture;
    std::array<engine::FilePath, 4> listed_paths;
    std::uint32_t id = 0;
    std::array<float, 3> texture_repeats;
    float detail_mask_repeats;
    TrapezoidRange height_trapezoid;
    TrapezoidRange slope_trapezoid;
    std::array<float, 2> strength_and_noise_strength;
    float noise_scale;
    float noise_contrast;
    float noise_bias;
    float height_map_scale;
    float detail_fade_start;
    float detail_fade_end;
    bool autopaint_enabled;
    bool height_map_enabled;
    TerrainLayerDetailMode detail_mode;

    void reset_to_defaults();
    TerrainLayerValues* assign_moved(TerrainLayerValues& other);
    void assign_values(TerrainLayerValues const& source);
    void assign(TerrainLayerValues const& source);
    void assign_unique_id();
    std::array<engine::FilePath*, 10> paths();
    static void convert_legacy_coverage_and_noise(float& coverage, float& noise);
};

struct TerrainLayerChunkData {
    std::string name;
    std::array<engine::FilePath, 4> textures;
    std::string listed_paths;
    engine::FilePath autoplant_object;
    std::array<float, 3> texture_repeats;
    TrapezoidRange height_trapezoid;
    TrapezoidRange slope_trapezoid;
    bool inner_points_given = true;
    std::array<float, 2> strength_and_noise_strength;
    float noise_scale;
    float height_map_scale;
    float relative_noise_contrast;
    float relative_noise_bias;
    bool autopaint_enabled;
    bool height_map_enabled;
    bool coverage_and_noise_current = true;
};
}
