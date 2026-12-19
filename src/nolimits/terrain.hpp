#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bit_matrix.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/entity_message_user_defined.hpp"
#include "engine/file_path.hpp"
#include "engine/flags.hpp"
#include "engine/foot_step_material_mask.hpp"
#include "engine/foot_step_sound_setup.hpp"
#include "engine/game_object.hpp"
#include "engine/game_object_message.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/index_slice.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/occlusion_water_tile.hpp"
#include "engine/ref_object.hpp"
#include "engine/shader_flag.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"
#include "engine/view_state.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/ref_object_list.hpp"
#include "nolimits/terrain_layer_values.hpp"
#include "nolimits/terrain_mesh_indices.hpp"
#include "nolimits/terrain_tile_bands.hpp"
#include "nolimits/terrain_vertex.hpp"
#include "nolimits/water_texture_settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace engine {
struct IndexBuffer;
struct Material;
struct Octree;
struct PartialTexture;
struct RefObject;
struct Shader;
struct Texture;
struct VertexBuffer;
struct VertexBufferWriter;
struct VertexInputLayout;
struct RendererContext;
struct XMLTagElement;
}

namespace nolimits {
struct TerrainGridIndex {
    std::int32_t x = 0;
    std::int32_t z = 0;
};

struct TerrainEditRecord;
struct FlaggedVertices;
struct SelectionBounds;
struct TileSplit;

struct Terrain;
struct TerrainTile;
struct Park;
struct TunnelConvexIntersector;

enum class TunnelAttachment {
    untouched,
    nearby,
    carved,
};

struct TerrainWaterCutout {
    std::array<engine::Vector2<float>, 3> corners;
    std::int32_t owner_id = 0;
};

void const* terrain_tile_message_name();

struct TerrainVertexPair {
    std::int32_t tile = 0;
    std::int32_t local = 0;
};

struct TerrainShaderEntry {
    engine::IntrusivePointer<engine::RefObject> key;
    std::shared_ptr<engine::Shader> shader;
};

struct TerrainVertexAllocation {
    std::shared_ptr<engine::VertexBuffer> buffer;
    std::int32_t option = 0;
};

struct TerrainPooledBuffer {
    std::shared_ptr<engine::VertexBuffer> buffer;
    std::shared_ptr<engine::Shader> shader;
};

struct TerrainTile : engine::GameObject {
    TerrainTile(Terrain& owner, TerrainGridIndex const& origin, std::int32_t level_count, std::int32_t pending_flag);
    bool handle_message(void* message) override;
    void on_inserted_into_octree(engine::Octree* octree) override;
    void on_removed_from_octree(engine::Octree* octree) override;
    void render(engine::ViewState const* view, std::int32_t level_of_detail) override;

    Terrain* terrain = nullptr;
    struct TileMesh;
    engine::IntrusivePointer<TileMesh> tile_mesh;
    std::shared_ptr<TerrainShaderEntry> shader_entry;
    std::shared_ptr<engine::Shader> shader;
    std::shared_ptr<engine::VertexInputLayout> vertex_input_layout;
    std::shared_ptr<engine::VertexBuffer> vertex_buffer;
    std::int32_t first_vertex = 0;
    std::int32_t mesh_vertex_count = 0;
    std::int32_t vertex_input_option = 0;
    std::int32_t index_offset = -1;
    std::int32_t detail_level_count = 0;
    float primary_detail_error = 0;
    std::int32_t origin_x = 0;
    std::int32_t origin_z = 0;
    std::int32_t map_index = -1;
    float map_scale_x = 0;
    float map_scale_z = 0;
    float map_offset_x = 0;
    float map_offset_z = 0;
    engine::Vector2<float> map_world_scale;
    engine::Vector2<float> map_world_offset;
    std::array<float, 5> detail_levels = {};
    float secondary_detail_error = 0;
    engine::BitMatrix occupancy;
    std::vector<TerrainWaterCutout> water_cutouts;
    engine::AxisAlignedBoundingBox water_box;
    engine::OcclusionWaterTile water_tile;
    std::array<std::int8_t, 8> layer_channels = {};
    std::uint8_t layer_channel_count = 0;
    std::uint8_t resolution_flags = 0;
    bool detail_levels_applied = false;

    void remove_water_cutouts(std::int32_t owner_id);
    TunnelAttachment attach_tunnels(engine::JobState& job, RefObjectList const& candidates);
    bool detach_tunnels(engine::JobState& job, RefObjectList const& detached);
    bool apply_water_cutouts(engine::JobState& job, RefObjectList* tunnels, std::int32_t owner_id);
    void build_occupancy_mask();

    struct TileMeshVertex {
        engine::Vertex vertex;
        std::array<std::uint8_t, 8> layer_levels;
        std::array<std::uint8_t, 8> morph_layer_levels;
        std::int32_t dominant_layer = 0;
    };

    struct IntersectFaceList : engine::FaceList {
        ~IntersectFaceList() override;
        std::int32_t face_count() const override;
        engine::StandardFace* face(std::int32_t index) const override;

        std::vector<engine::StandardFace> faces;
    };

    struct IntersectMesh {
        engine::IndexSlice index_slice;
        std::vector<TileMeshVertex> vertices;
        IntersectFaceList face_list;
        std::shared_ptr<engine::IndexBuffer> index_buffer;

        TileMeshVertex const& checked_vertex(std::int32_t index) const;
    };

    std::unique_ptr<IntersectMesh> intersect_mesh;
    RefObjectList nearby_tunnels;
    RefObjectList cutting_tunnels;

    bool is_intersect_mode() const;
    bool set_intersect_mode(bool enabled);
    void reset_intersect_mesh();
    bool keep_reaching_tunnels(RefObjectList& candidates, bool fitted_bounds);
    bool cut_face_by_tunnels(std::size_t face_index, RefObjectList const& tunnels);
    bool cut_all_faces_by_tunnels(RefObjectList const& tunnels);
    void limit_intersect_vertices();
    void compact_intersect_vertices();
    void rebuild_intersect_indices();
    void refresh_intersections(bool geometry_changed);

    struct TileMesh : engine::MeshBase {
        explicit TileMesh(TerrainTile const* owner);
        std::int32_t get_vertex_count() const override;
        void get_vertex(std::int32_t index, engine::Vertex* output) const override;
        void get_vertex_position(std::int32_t index, engine::Vector3<float>* output) const override;
        bool get_vertex_attribute(engine::MeshAttributeType type, std::int32_t attribute, std::int32_t index, void* output) const override;
        engine::FootStepMaterialMask triangle_foot_step_material_mask(std::int32_t index) const override;
        engine::FaceList* node_container() const override;

        TerrainTile const* tile = nullptr;
    };

    void release_resources();
    void rebuild_vertex_buffers(engine::JobState& job, bool rebuild_material);
    void compute_secondary_detail_error();
    void build_material(engine::JobState& job);
    void build_mesh_buffers();
    void update_water_tile(TileMesh const* mesh);
    void build_bounds(engine::JobState& job);
    void assign_layer_channels();
    bool occupancy_overlaps(float first_x, float first_z, float second_x, float second_z) const;
    void split_face_by_plane(engine::StandardFace const& face, engine::Plane<float> const& plane, std::vector<TileMeshVertex> const& vertices,
                             std::int32_t first_new_index, TileMeshVertex* new_vertices, std::int32_t* new_vertex_count,
                             engine::StandardFace* new_faces, std::int32_t* first_face_count, std::int32_t* second_face_count) const;
    TerrainGridIndex grid_index_of_tile_vertex(std::int32_t vertex_index) const;
    std::size_t carved_triangle_count() const;
    void carved_triangle(std::int32_t index, std::array<std::int32_t, 3>& vertices) const;
    void carved_vertex(std::int32_t index, engine::Vertex& vertex) const;
    void tile_vertex(std::int32_t vertex_index, engine::Vertex& vertex, bool position_only) const;
    bool tile_vertex_attribute(engine::MeshAttributeType type, std::int32_t attribute, std::int32_t vertex_index, void* output) const;
    void fit_bounds(TerrainTileBands& bands, float& error, std::int32_t first_row, std::int32_t last_row, std::int32_t first_column,
                    std::int32_t last_column) const;
    void build(engine::JobState& job);
    engine::Vector3<float> fit_point(std::int32_t row, std::int32_t column) const;
    std::int32_t tile_vertex_total() const;
    std::int32_t terrain_vertex_total() const;
    float detail_level(engine::ViewState const* view, float maximum_level, bool raised_minimum) const;

private:
    static std::uint8_t blended_level(float first_weight, std::uint8_t first, float second_weight, std::uint8_t second, float third_weight,
                                      std::uint8_t third);
    static float blended_channel(float first_weight, std::uint32_t first, float second_weight, std::uint32_t second, float third_weight,
                                 std::uint32_t third, std::uint32_t shift);
    static void store_level(void* output, std::uint8_t level);
    static std::uint32_t channel_shift(std::int8_t channel);
    static TileMeshVertex const& checked_vertex(std::vector<TileMeshVertex> const& mesh_vertices, std::int64_t index);
    static bool is_behind_every_plane(TunnelConvexIntersector const& intersector, std::vector<TileMeshVertex> const& mesh_vertices,
                                      engine::StandardFace const& face);
    static std::int32_t classify_face_against_tunnel(TunnelConvexIntersector const& intersector, engine::StandardFace const& face,
                                                     std::vector<TileMeshVertex> const& mesh_vertices);
};

std::int32_t classify_face_against_tunnel(TunnelConvexIntersector const& intersector, engine::StandardFace const& face,
                                          std::vector<TerrainTile::TileMeshVertex> const& vertices);

struct TerrainDetailLevel {
    float level = 0;
    bool raised_minimum = false;
};

struct TerrainVertexParents {
    std::int32_t first = 0;
    std::int32_t second = 0;
};

void interpolate_vertex_normals(engine::Vector3<float> const& first, engine::Vector3<float> const& second, engine::Vector3<float> const& third,
                                engine::Plane<float> const& plane, engine::Vector3<float> const& point, engine::Vector3<float> const& first_normal,
                                engine::Vector3<float> const& second_normal, engine::Vector3<float> const& third_normal,
                                engine::Vector3<float>& normal);

struct AutomaticLayerLookup {
    TerrainLayerValues const* (*function)(void const* context, std::size_t index) = nullptr;
};

bool evaluate_automatic_layer_weights(std::size_t layer_count, AutomaticLayerLookup layer_values_at, void const* context, float* weights, float x,
                                      float height, float z, float slope);

struct NLSceneObject;
struct SceneObjectInstance;
struct TerrainViewJob;

struct TerrainScatterCell {
    engine::IntrusivePointer<SceneObjectInstance> instance;
    std::int32_t x = 0;
    std::int32_t z = 0;
};

struct TerrainScatterSlot {
    std::shared_ptr<NLSceneObject> scene_object;
    std::vector<TerrainScatterCell> cells;
    std::unique_ptr<engine::Octree> octree;
    std::int32_t ring_size = 0;
    std::int32_t origin_x = INT32_MIN;
    std::int32_t origin_z = INT32_MIN;
    engine::Vector3<float> rotation_spread;

    TerrainScatterSlot();
    TerrainScatterSlot(TerrainScatterSlot&&) = default;
    TerrainScatterSlot(TerrainScatterSlot const&) = delete;
    TerrainScatterSlot& operator=(TerrainScatterSlot const&) = delete;
    ~TerrainScatterSlot();
    void reset();
};

struct TerrainMapEntry {
    std::unique_ptr<engine::PartialTexture> texture;
    std::int32_t first_x = 0;
    std::int32_t first_z = 0;
    std::int32_t last_x = 0;
    std::int32_t last_z = 0;
};

std::int32_t dominant_layer_from_weights(std::array<std::uint32_t, 3> const& layer_weights);
float terrain_height_from_stored(std::int32_t stored);

enum class TerrainState {
    pooling_disabled = 1u << 0,
    computed = 1u << 1,
    normal_maps_dirty = 1u << 2,
    tiles_in_octree = 1u << 3,
    view_job_pending = 1u << 4,
};
}

template <>
inline constexpr bool is_flag_enum<nolimits::TerrainState> = true;

namespace nolimits {
struct Terrain {
    TerrainState state_flags{};
    std::int32_t tile_count_x = 0;
    std::int32_t tile_count_z = 0;
    std::int32_t vertex_count_x = 0;
    std::int32_t vertex_count_z = 0;
    std::int32_t vertex_count = 0;
    std::int32_t tile_size = 0;
    std::uint32_t tile_shift = 0;
    std::int32_t tile_mask = 0;
    std::int32_t tile_vertex_count = 0;
    std::int32_t quads_per_dimension = 0;
    double extent_x = 0;
    double extent_z = 0;
    double half_size_x = 0;
    double half_size_z = 0;
    double vertex_spacing = 0;
    double inverse_vertex_spacing = 0;
    double inverse_tile_size = 0;
    std::vector<TerrainVertex> vertices;
    Park* owner_park = nullptr;
    engine::IntrusivePointer<engine::GameObject> scene_object;
    std::array<std::shared_ptr<engine::Shader>, 2> water_shaders;
    std::vector<std::int32_t> tile_vertex_levels;
    std::vector<TerrainVertexParents> tile_vertex_parents;
    std::vector<std::uint8_t> full_resolution_diagonal_flips;
    std::vector<std::uint8_t> half_resolution_diagonal_flips;
    std::vector<engine::IntrusivePointer<TerrainTile>> tiles;
    std::vector<std::weak_ptr<TerrainShaderEntry>> shader_entries;
    std::vector<TerrainPooledBuffer> full_resolution_buffers;
    std::vector<TerrainPooledBuffer> half_resolution_buffers;
    engine::IntrusivePointer<TerrainViewJob> view_job;
    std::vector<TerrainMapEntry> map_entries;
    std::int32_t dirty_min_x = -1;
    std::int32_t dirty_max_x = -1;
    std::int32_t dirty_min_z = -1;
    std::int32_t dirty_max_z = -1;
    std::array<std::shared_ptr<engine::VertexBuffer>, 2> water_vertex_buffers;
    std::shared_ptr<engine::IndexBuffer> water_index_buffer;
    std::int32_t tile_span = 0;
    std::array<std::shared_ptr<engine::VertexInputLayout>, 2> mesh_layouts;
    std::array<engine::IndexSlice, 128> mesh_index_slices;
    std::shared_ptr<engine::IndexBuffer> mesh_indices;
    std::vector<engine::IndexSlice> full_mesh_slices;
    std::vector<engine::IndexSlice> half_mesh_slices;
    engine::StandardFaceList level_zero_face_list;
    engine::StandardFaceList level_one_face_list;
    std::shared_ptr<engine::Shader> second_pass_water_shader;
    std::shared_ptr<engine::Shader> first_pass_water_shader;
    std::shared_ptr<engine::Shader> water_cutout_shader;
    std::int32_t detail_level_count = 0;
    std::int32_t mesh_level_count = 0;
    std::vector<std::int32_t> tile_vertex_indices;
    std::vector<std::int32_t> tile_vertex_grid_indices;
    engine::gui::Rect selection_rect;
    std::int32_t modify_influence_size = 0;
    static inline bool automatic_painting = true;
    mutable bool water_visible = false;
    std::array<std::vector<TerrainScatterSlot>, 8> scatter_slots;
    std::int32_t layer_count = 0;
    engine::gui::Rect dirty_rect;
    engine::Vector4<float> water_light_direction;
    engine::Vector3<float> water_tint;
    engine::Vector3<float> water_color;
    WaterTextureSettings water;
    std::array<TerrainLayerValues, 8> texture_layers;
    std::array<std::shared_ptr<engine::FootStepSoundSetup>, 8> foot_step_sound_setups;

    explicit Terrain(engine::JobState& job);
    Terrain(engine::JobState& job, std::int32_t quads, std::int32_t border_width, float extent);
    Terrain(Terrain const&) = delete;
    Terrain& operator=(Terrain const&) = delete;
    ~Terrain();
    void build_tile_vertex_order();
    void build_diagonal_flip_tables();
    void build_tile_vertex_hierarchy();
    engine::IndexSlice const& mesh_index_slice(std::int32_t level, std::uint32_t mask) const;
    engine::FootStepSoundSetup const* layer_foot_step_sounds(std::int32_t layer) const;
    float vertex_height(std::int32_t index) const;
    void vertex_normal(TerrainGridIndex const& index, engine::Vector3<float>& normal, engine::Vector3<float>* tangent) const;
    void triangle_at(float x, float z, std::array<engine::Vector3<float>, 3>& corners, std::array<TerrainGridIndex, 3>& indices) const;
    void height_and_normal_at(engine::Vector3<float>& point, engine::Vector3<float>& normal, bool smooth_normal) const;
    void terrain_vertex(std::int32_t x, std::int32_t z, engine::Vertex& vertex, bool position_only) const;
    TerrainVertexPair vertex_pair(std::int32_t x, std::int32_t z) const;
    float height_at(float x, float z, engine::Vector3<float>* normal) const;
    bool grid_index_at(engine::GameObject const* object, engine::Vector3<float> const* position, TerrainGridIndex* index) const;
    std::int32_t dominant_layer_at(float x, float z) const;
    std::int32_t dominant_layer_of_indices(std::array<TerrainGridIndex, 3> const& indices) const;
    std::vector<TerrainDetailLevel> begin_compute_detail_levels(engine::ViewState const& view) const;
    void apply_detail_levels(std::vector<TerrainDetailLevel>& levels) const;
    bool setup_render(engine::ViewState const& view);
    void setup_layer_render(engine::ViewState const& view);
    void render_plants(engine::ViewState const& view);
    bool is_area_unoccupied(float x, float z, float radius) const;
    std::uint8_t diagonal_flip(std::int32_t x, std::int32_t z) const;
    void place_on_surface(engine::Vector3<float>& position, engine::Vector3<float>& angles, bool compute_angles) const;
    bool update_water_visibility(engine::ViewState const& view) const;
    void interpolate_half_resolution_vertices();
    void tiles_of_vertex(std::int32_t x, std::int32_t z, std::array<TerrainTile*, 4>& containing_tiles,
                         std::array<std::int32_t, 4>& vertex_indices) const;
    void normalize_layer_weights(TerrainVertex& vertex, std::uint8_t const* intensities) const;
    void automatic_layer_weights(std::array<float, 4> const& neighbor_heights, std::array<bool, 8> const& manual_layers,
                                 std::array<std::uint8_t, 8>& intensities, float x, float height, float z) const;
    void process_changed_vertices();
    void reset_mesh_resources();
    void remove_tiles_from_octree();
    void add_tiles_to_octree();
    void load_layer_foot_step_sounds();
    void release_shader_entry(std::shared_ptr<TerrainShaderEntry>& entry, std::shared_ptr<engine::Shader>& shader);
    std::shared_ptr<engine::Shader> first_water_shader(engine::JobState& job);
    std::shared_ptr<engine::Shader> second_water_shader(engine::JobState& job);
    void create_maps(bool normal_maps);
    void update_maps(bool normal_maps);
    float modify_weight(std::int32_t x, std::int32_t z, std::int32_t influence_size) const;
    void set_vertex_height(TerrainEditRecord* record, float height, std::int32_t x, std::int32_t z, bool relative);
    void request_autopaint(TerrainEditRecord* record, std::int32_t x, std::int32_t z, bool clear_manual_layers);
    void smooth_vertices(TerrainEditRecord* record, bool all, bool soft_selection);
    void average_vertices(TerrainEditRecord* record, bool all);
    void modify_heights(TerrainEditRecord* record, std::int32_t amount, bool smooth_result, bool limit_to_extremes);
    void set_layer_weight(TerrainEditRecord* record, std::int32_t layer, std::int32_t x, std::int32_t z, float value, bool absolute);
    void mark_vertex_dirty(std::int32_t x, std::int32_t z, bool geometry, bool layers);
    void begin_modification(std::int32_t influence_size, TerrainEditRecord* record, bool reset_recorded);
    void extend_soft_selection(std::int32_t first_x, std::int32_t first_z, std::int32_t last_x, std::int32_t last_z, std::int32_t influence_size);
    void finish_modification(TerrainEditRecord* record, bool reset_recorded);
    void restore_previous_vertices(TerrainEditRecord const* record);
    void restore_changed_vertices(TerrainEditRecord const* record);
    void update_changed_vertices(engine::JobState& job, bool flag_eight, bool flag_two, bool flag_sixteen, bool flag_four);
    void compute(engine::JobState& job, Park* park);
    void finish(std::int32_t layer_count);
    std::int32_t first_selected_vertex() const;
    void update_selection_bounds(std::int32_t influence_size);
    std::int32_t next_selected_vertex(std::int32_t after) const;
    void apply_changes(engine::JobState& job, std::int32_t argument);
    void load_scatter_slot(engine::JobState& job, engine::FilePath const& path, std::vector<TerrainScatterSlot>& slots, std::mt19937& random);
    std::shared_ptr<TerrainShaderEntry> build_shader(engine::JobState& job, std::vector<std::shared_ptr<engine::Texture>>& textures,
                                                     std::vector<engine::Vector4<float>> const& layer_vectors);
    engine::VertexBufferWriter allocate_tile_vertices(engine::RendererContext* context, std::shared_ptr<engine::Shader> const* shader, bool half_resolution,
                                                    bool cached, std::int32_t vertex_count, TerrainVertexAllocation* allocation, std::int32_t* first_vertex);
    void release_texture_entry(std::shared_ptr<engine::VertexBuffer>& vertex_buffer, std::int32_t first, std::int32_t count);
    bool is_vertex_selected(TerrainGridIndex const* index) const;
    void set_vertex_selected(TerrainGridIndex index, bool selected);
    void render_water_below(engine::ViewState* view_state, bool first_pass);
    void render_water_surface(engine::RendererContext* context, engine::ViewState* view_state, bool first_pass, bool reflection_pass);
    void render_water_cutout_polygons(engine::RendererContext* context, engine::ViewState* view_state);
    void create_water(engine::JobState& job);
    std::int32_t tile_vertex_index(std::int32_t offset_x, std::int32_t offset_z) const;
    void build_slice_table(TerrainIndexList& indices, std::vector<engine::IndexSlice>& table, std::int32_t level_iterations, std::int32_t level_shift,
                           std::int32_t variants, std::int32_t variant_offset, std::int32_t variant_stride, engine::JobProgressStep* progress);
    void build_collision_faces(TerrainIndexList& indices, std::int32_t level, engine::StandardFaceList& face_list);
    void initialize_vertices();
    void initialize_vertex_tables();
    void create_tiles(engine::JobState& job, std::int32_t border_width);
    void create_water_shaders(engine::JobState& job);
    void update_scatter_slot(std::size_t layer, TerrainScatterSlot& slot, engine::ViewState const& view, engine::JobState& job) const;
    void build_flip_table(std::vector<std::uint8_t>& flips, std::int32_t cells, std::int32_t entry, std::int32_t vertex_step) const;
    void place_tiles_on_map(std::int32_t chunk_index, std::int32_t texture_width, std::int32_t texture_height, std::int32_t tile_x_base,
                            std::int32_t tile_z_base, std::int32_t x_tile_count, std::int32_t z_tile_count);
    FlaggedVertices count_flagged_vertices(std::uint8_t mask) const;
    SelectionBounds measure_selection();
    void apply_selection_bounds(SelectionBounds const& bounds, std::int32_t influence_size);
    void build_water_indices(TerrainIndexList& indices, std::int32_t level, std::int32_t mask);
    void append_water_slice(TerrainIndexList& indices, std::int32_t level, std::int32_t mask);
    void fill_water_color(engine::JobState& job);
    std::shared_ptr<engine::Shader> create_water_shader(engine::JobState& job, std::shared_ptr<engine::Shader>& slot,
                                                      engine::IntrusivePointer<engine::Material> (*create_material)(engine::JobState&, WaterTextureSettings const&, float));
    void upload_water_mesh(engine::RendererContext* context, engine::StandardMesh& mesh, std::shared_ptr<engine::Shader> const& shader, std::size_t slot);
    std::int32_t next_flagged_vertex(std::int32_t after, std::uint8_t mask) const;
    std::int32_t next_manually_painted_vertex(std::int32_t after) const;
    std::int32_t first_flagged_vertex(std::uint8_t mask) const;
    TerrainTile* tile_at(std::int32_t index, bool& found) const;
    bool select_marker_rectangle();
    void update_edit_state();
    template <typename Format>
    void write_vertex_values(std::string& values, std::string& temporary, Format format) const;
    void write_layers(engine::JobState& job, engine::XMLTagElement* root, engine::FilePath const& path) const;
    void footer_ground_height_range(bool flat, bool ignore_water_level, float* minimum, float* maximum, float x, float z, float size, float rotation) const;
    engine::Vector3<float> footer_ground_position(bool flat, bool ignore_water_level, float x, float z, float size, float rotation, float height_offset) const;
    std::int32_t tile_coordinate(std::int32_t index) const;
    std::int32_t tile_offset(std::int32_t index) const;
    TileSplit split_grid_index(std::int32_t index) const;
    std::int32_t checked_tile_vertex(std::int32_t vertex_index) const;
    TerrainVertexParents checked_parents(std::int32_t slot, std::int32_t tile_vertices) const;
    template <typename Visitor>
    void visit_all_vertices(Visitor visit);
    template <typename Visitor>
    void visit_selected_vertices(Visitor visit);
    void build_mesh_indices(TerrainIndexList& indices, std::int32_t level, std::uint32_t mask);
    engine::IndexSlice slice_from_index(std::int32_t first_index) const;
    void place_scatter_object(TerrainScatterSlot const& slot, TerrainScatterCell const& cell, std::int32_t x, std::int32_t z, engine::Vector3<float>& position,
                              engine::JobState& job) const;
    void update_scatter_cell(std::size_t layer, TerrainScatterSlot const& slot, TerrainScatterCell const& cell, std::int32_t x, std::int32_t z,
                             engine::JobState& job) const;
    bool layer_density_admits(std::size_t layer, std::array<TerrainGridIndex, 3> const& indices, std::int32_t x, std::int32_t z) const;
    static double random_normal(double mean, double deviation, std::mt19937& random);
    bool slice_has_triangle(engine::IndexSlice const& slice, std::int32_t first_vertex, std::int32_t second_vertex) const;
    void set_layer(std::int32_t index, TerrainLayerValues const& layer);

private:
    static std::shared_ptr<engine::Shader> create_water_shader(engine::JobState& job, engine::Material* material, engine::ShaderFlag flags);
    static engine::IntrusivePointer<engine::Material> create_water_depth_material(engine::JobState& job, WaterTextureSettings const& settings, float wind_azimuth);
    static engine::IntrusivePointer<engine::Material> create_water_forward_material(engine::JobState& job, WaterTextureSettings const& settings,
                                                                                float wind_azimuth);
    static void warn_about_scatter_path(engine::FilePath const& path, char const* format);
    static bool matches_entry(engine::Material const& material, std::vector<std::shared_ptr<engine::Texture>> const& textures,
                              std::vector<engine::Vector4<float>> const& layer_vectors);
    static float clamped_to_half_size(float value, double half_size);
    static std::int32_t stored_height(float height);
    static std::int32_t rounded_cell(float position, float spacing);
    static std::int32_t clamped_index(std::int32_t index, std::int32_t last);
    static float world_coordinate(std::int32_t index, double spacing, double half_size);
    static void extend_lower_bound(std::int32_t& bound, std::int32_t value);
    static void extend_upper_bound(std::int32_t& bound, std::int32_t value);
    static std::int32_t power_of_two_extent(std::int32_t width);
    static std::int32_t positive_remainder(std::int32_t value, std::int32_t divisor);
};

std::int32_t& terrain_triangle_cache_size();

std::shared_ptr<engine::Texture> load_water_bump_texture(engine::JobState& job, WaterTextureSettings const& settings);

}
