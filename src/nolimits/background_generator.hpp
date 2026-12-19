#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/background.hpp"
#include "nolimits/background_plant_slot.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/environment_background_layer.hpp"
#include "nolimits/environment_river.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct Bitmap;
struct Model;
struct StandardMesh;

template <typename Object>
class IntrusivePointer;
}

namespace nolimits {
struct BackgroundHeightGridScope;
struct BackgroundLayerBitmaps;
struct LayerStack;
struct LayerVectors;
struct Terrain;
struct Settings;
struct TerrainLayerValues;

struct BackgroundGenerator {
    std::vector<EnvironmentBackgroundLayer> background_layers;
    std::vector<EnvironmentRiver> environment_rivers;
    std::array<BackgroundPlantSlot, 3> plants;
    std::array<float, 3> plant_intensities = {};
    std::array<float, 2> base_heights = {};
    float blend_half_size = 0;
    float blend_radius = 0;
    std::array<float, 2> perlin_offsets = {};
    float perlin_persistence = 0;
    std::array<float, 2> ground_heights = {};
    float blend_threshold = 0;
    std::array<float, 2> blend_tangents = {};
    float detail_blend = 0;
    std::array<std::int32_t, 2> detail_resolutions = {};
    std::int32_t texture_resolution = 0;
    std::int32_t sample_count = 0;
    bool blends_with_terrain = false;
    float perlin_size = 0;
    float inverse_perlin_size = 0;
    float minimum_height = 0;
    float maximum_height = 0;
    float inverse_height_range = 0;
    std::int32_t octave_count = 0;
    std::int32_t ground_alpha_resolution = 0;
    std::array<double, 32> octave_amplitudes = {};
    std::vector<float> height_samples;
    engine::IntrusivePointer<engine::StandardMesh> ground_object;
    std::vector<std::uint8_t> ground_alpha;
    std::vector<BackgroundRiver> rivers;
    Terrain const* terrain = nullptr;
    std::int32_t worker_count = 0;
    bool dispatches_with_priority = false;

    BackgroundPlantSlot& plant(std::size_t index) {
        return plants[index];
    }

    explicit BackgroundGenerator(Terrain* terrain);
    BackgroundGenerator(BackgroundGenerator const&) = delete;
    BackgroundGenerator& operator=(BackgroundGenerator const&) = delete;

    float fractal_noise(float x, float y) const;
    void set_perlin_size(float size);
    void apply_environment(Environment const& environment, Settings const& settings);
    bool terrain_height_at(engine::Vector3<float>* position);
    float terrain_edge_height(float x, float blend, float z) const;
    float ground_height(float x, float raw_height, float z, bool carves_rivers) const;
    float carve_rivers(float x, float height, float z) const;
    void generate_trees(engine::JobState* job, engine::Model* model);
    void generate_ground(engine::StandardMesh* mesh);
    void generate_temp_heights();
    void generate_texture(engine::JobState* job, engine::Bitmap* ground_bitmap, std::int32_t layer_count, TerrainLayerValues const* layers,
                          BackgroundLayerBitmaps const* bitmaps);
    void generate_normal_texture(engine::Bitmap* bitmap, std::int32_t mode);
    void release_ground();
    void reset();
    void build_water_model(engine::StandardMesh* ground_mesh, engine::Model* water_model);
    void generate_models(engine::JobState* job, engine::IntrusivePointer<engine::Model>* ground_model, engine::IntrusivePointer<engine::Model>* water_model,
                         engine::Bitmap* first_bitmap, engine::Bitmap* second_bitmap, std::int32_t mode);
    void add_plants(engine::JobState* job, engine::Model* model);
    void fill_height_sample_rows(std::int32_t size, double radius_squared, std::int32_t first, std::int32_t last);
    void append_environment_layers(engine::JobState* job, LayerStack& stack);
    void clear_ground_alpha(std::int32_t resolution, std::uint32_t count);
    void collect_layer_bitmaps(engine::JobState* job, Terrain const* terrain, LayerVectors& vectors);
    float remap_height(float height, float& blend) const;
    float perlin_height(std::int32_t row, std::int32_t column) const;
    float blended_height(std::int32_t row, std::int32_t column, float terrain_free_height, float blend) const;
    void build_background_height_grid(BackgroundHeightGridScope* scope);
    void resize_layer_bitmap(engine::Bitmap* bitmap, float scale) const;
    static void compute_background_vertex_normals(engine::StandardMesh* mesh);
    static void remove_background_triangles_below_water(engine::StandardMesh* mesh, bool* found_below_water);
    static void build_background_ring_mesh(std::int32_t ring_count, std::int32_t column_count, float inner_radius, float outer_radius, float exponent,
                                           engine::StandardMesh* mesh, engine::RefObject* material, std::int32_t add_center);

private:
    static engine::Vector2<float> resize_to_resolution(float resolution_value, std::int32_t resolution, float limit, float radius, engine::Bitmap& bitmap,
                                                     bool srgb);
    static float fold_direction(float value);
    static std::int32_t grid_coordinate(float folded);
    static float smooth_step(float ratio);
};
}
