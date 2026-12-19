#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/game_object.hpp"
#include "engine/job_state.hpp"
#include "engine/properties.hpp"
#include "engine/ref_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/shader_flag.hpp"
#include "nolimits/beam_profile.hpp"
#include "nolimits/material_cache_file_key.hpp"
#include "nolimits/material_cache_texture_key.hpp"
#include "nolimits/material_cache_keys.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/path_curb_segment.hpp"
#include "nolimits/path_data.hpp"
#include "nolimits/path_shader_key.hpp"
#include "nolimits/path_outlines.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace engine {
struct RendererContext;
struct Shader;
}

namespace engine::gui {
struct ListView;
}

namespace nolimits {

struct EditView;
struct FinalRenderStaticLODObject1;
struct Paths;
struct Park;
struct Terrain;
struct PathTextureSelection;
struct TerrainVertexPair;

enum class PathSelectionStep {
    none,
    started,
    ended,
    arc,
    arc_confirmed,
    finished,
};

struct PathReleaseCell {
    bool marked = false;
    bool counted = false;
};

struct PathTableEntry {
    engine::IntrusivePointer<engine::RefObject> material;
    std::unique_ptr<MaterialCacheColorKey> color_key;
    std::unique_ptr<MaterialCacheColorKey> autometal_color_key;
    std::unique_ptr<std::uint16_t> autometal_flags_key;
    std::unique_ptr<engine::FilePath> path_key;
    std::unique_ptr<std::uint16_t> named_flags_key;
    std::unique_ptr<MaterialCacheFileKey> file_key;
    std::unique_ptr<MaterialCacheTextureKey> texture_key;
};

struct PathTable {
    std::vector<PathTableEntry> entries;
    std::map<PathShaderKey, std::shared_ptr<engine::Shader>> shaders;

    PathTable() = default;
    PathTable(PathTable const&) = delete;
    PathTable& operator=(PathTable const&) = delete;
    std::shared_ptr<engine::Shader> find_shader(engine::RefObject* material, engine::ShaderFlag const& flags) const;
    void insert_shader(engine::RefObject* material, engine::ShaderFlag const& flags, std::shared_ptr<engine::Shader> shader);
    PathTableEntry& append_empty_entry();
    engine::IntrusivePointer<engine::RefObject> cached_named_material(char const* name, std::uint16_t const* flags);
};

struct PathCentreLineHit {
    float squared_distance;
    float height;
};

struct PathSurfaceHit {
    std::int32_t index;
    engine::Vector3<float> position;
};

struct PathEntry {
    engine::IntrusivePointer<engine::GameObject> game_object;
    engine::IntrusivePointer<engine::GameObject> secondary_object;
    std::vector<std::int32_t> terrain_cell_indices;
    std::map<std::pair<std::int32_t, std::int32_t>, PathReleaseCell> release_cells;
    std::vector<engine::IntrusivePointer<engine::Entity>> owned_objects;
    std::vector<PathCurbSegment> curb_segments;
    engine::AxisAlignedBoundingBox bounds;
    PathData data;
    PathOutlines outlines;
    bool rebuild_pending;
    bool has_later_twin;
    bool in_octree;

    PathEntry();
    PathEntry(PathEntry&& other) noexcept;
    PathEntry& operator=(PathEntry&& other) noexcept;
    ~PathEntry();

    void mark_covered_terrain_cells(Terrain const* terrain);
    void rebuild_cells(void* unused, std::int32_t index, Paths* manager);
    void rebuild_geometry(engine::JobState* job, std::int32_t index, PathTable* table, Paths* manager, Paths* same_manager);
    void clip_pass_with_quads(Paths* manager, std::int32_t index, PathEntry* other, float margin);
    void clip_pass_with_path_ends(Paths* manager, std::int32_t index, PathEntry* other, float radius);
    engine::AxisAlignedBoundingBox padded_path_box(float margin) const;
    std::optional<PathCentreLineHit> centre_line_hit(engine::Vector3<float> const& point, float margin) const;
    bool owns(engine::GameObject const* object) const;
    void apply_covered_span(Paths* manager, std::int32_t index, std::size_t position, engine::Vector3<float> const& first, engine::Vector3<float> const& second);
    void swap_path_entries(PathEntry* second);
    void decrement_release_counts(std::vector<std::uint32_t>& release_counts);

private:
    static void merge_curb_segment_ends(std::vector<PathCurbSegment>* segments, std::int32_t index);
    static void bridge_curb_segment_gaps(std::vector<PathCurbSegment>* segments, std::int32_t index);
};

enum class PathMaterialVariant {
    blank,
    decal,
    lit,
    curb,
};

struct PathMaterialSurface {
    std::string display_name;
    std::string id;
    engine::FilePath preview_path;
    std::array<engine::FilePath, 5> texture_paths;
    float bump_height = 2.2f;
    float parallax_scale = 0.05f;
    float cloud_layer_uv_scale = 0.17f;
    float cloud_layer_scale = 0.8f;
    float cloud_layer_bias = 0.5f;
    float roughness_scale = 1;
    float roughness_bias = 0;
    float linear_color_multiplier_red = 1;
    float linear_color_multiplier_green = 1;
    float linear_color_multiplier_blue = 1;
    bool dx_normal_format = false;
    bool cloud_layer = false;
    bool bump_map = false;
    bool normalize_height_map = false;
    bool compress_diffuse_map = true;
    bool linear_mra_map = true;
    bool linear_diffuse_map = false;

    std::unique_ptr<engine::Properties> read_properties(engine::JobState& job, engine::FilePath const& path);
    engine::IntrusivePointer<engine::RefObject> load_resource(engine::JobState* job, PathMaterialVariant variant);

private:
    static engine::FilePath resolve_texture_path(engine::FilePath const& base_directory, std::string const& text);
};

struct PathMaterial {
    PathMaterialSurface surface;
    std::array<engine::IntrusivePointer<engine::RefObject>, 3> loaded_resources;
    std::array<float, 2> uv_scale = {1, 1};
    std::uint8_t index = 0xff;
    bool resources_loaded = false;

    PathMaterial() {
    }
    PathMaterial(PathMaterial&& other) noexcept;
    PathMaterial& operator=(PathMaterial&& other) noexcept;
    ~PathMaterial();

    bool read(engine::JobState& job, engine::FilePath const& path);
    void load_resources(engine::JobState* job);
};

struct PathCurbMaterial {
    PathMaterialSurface surface;
    engine::IntrusivePointer<engine::RefObject> shared_object;
    std::uint8_t index = 0xff;
    float width = 1;
    float height = 1;
    float height_above_path = 0.1f;
    std::uint32_t color = 0xffffffff;
    BeamType beam_type = BeamType::hollow_beam;

    PathCurbMaterial() {
    }
    PathCurbMaterial(PathCurbMaterial&& other) noexcept;
    PathCurbMaterial& operator=(PathCurbMaterial&& other) noexcept;
    ~PathCurbMaterial();

    bool read(engine::JobState& job, engine::FilePath const& path);
    engine::IntrusivePointer<engine::RefObject> prepare_curb_resources(engine::JobState* job, BeamType* curb_beam_type);
};

struct Paths {
    std::vector<PathEntry> entries;
    Park* owner_park = nullptr;
    std::unique_ptr<PathTable> table;
    std::vector<PathCurbMaterial> curb_materials;
    std::vector<PathMaterial> path_materials;
    engine::IntrusivePointer<engine::RefObject> shared_object;
    std::vector<std::uint32_t> release_counts;
    std::map<std::int32_t, std::int32_t> covered_cell_counts;
    engine::Vector3<double> first_selection_point;
    engine::Vector3<double> second_selection_point;
    double selection_arc_angle = 0;
    PathSelectionStep selection_step = PathSelectionStep::none;

    Paths();
    Paths(Paths const&) = delete;
    Paths& operator=(Paths const&) = delete;
    ~Paths();
    std::int32_t fill_path_texture_list(PathTextureSelection* selection, engine::gui::ListView* list);
    std::int32_t fill_curb_style_list(PathTextureSelection* selection, engine::gui::ListView* list);
    void clear_selection();
    PathData const* path_data_at(std::int32_t index) const;
    std::string const* curb_material_id(std::uint32_t index) const;
    std::string const* path_material_id(std::uint32_t index) const;
    void set_owner_park(Park* park);
    void load_curb_materials(engine::JobState& job, engine::FilePath const& path);
    void load_path_materials(engine::JobState& job, engine::FilePath const& path, bool requires_file);
    void add_curb_material(engine::JobState& job, engine::FilePath const& path);
    void add_path_material(engine::JobState& job, engine::FilePath const& path);
    void release_entries();
    void add_path_entry(engine::JobState* job, std::int32_t index, PathData const* data);
    void delete_path_entry(std::int32_t index);
    void flag_entries_with_later_twin();
    void rebuild_pending_entries();
    void snap_to_ground(engine::Vector3<double>* position, std::int32_t ignore_current_height, float margin);
    std::optional<PathSurfaceHit> surface_at(EditView* edit_view, engine::gui::Point const* point) const;
    std::optional<PathSurfaceHit> surface_below(engine::Vector3<float> const& start, float reach) const;
    std::optional<float> nearby_path_height(PathTextureSelection const* selection, engine::Vector3<double> const& cursor) const;
    void start_path_selection(engine::Vector3<double> const* start);
    void begin_path_end();
    void update_arc_selection(PathTextureSelection const* selection, engine::Vector3<double> const* cursor);
    void set_arc_angle(PathTextureSelection const* selection, double angle);
    void confirm_arc(PathTextureSelection const* selection);
    void set_path_end(PathTextureSelection const* selection, engine::Vector3<double> const* position);
    bool pick_path_cursor(PathTextureSelection const* selection, EditView* edit_view, engine::gui::Point const* point, bool snap_to_path, bool snap_enabled,
                          engine::Vector3<double>* cursor, bool* on_path, double* angle);
    bool build_path_data(PathTextureSelection const* selection, PathData* data);
    void apply_path(engine::JobState* job, PathData* data);
    std::unique_ptr<CreationMeshBuilder> build_mesh(engine::JobState* job, PathData const* data, bool raised, bool second_pass, PathOutlines* outlines);
    std::unique_ptr<CreationMeshBuilder> build_preview(engine::JobState* job_state, PathTextureSelection* selection, PathOutlines* outlines);
    void prepare_for_terrain(engine::JobState& job, Terrain* terrain);
    void apply_path_to_terrain(std::int32_t index, Terrain* terrain);
    void render(engine::RendererContext* context, engine::ViewState* view_state);
    bool add_path(std::string const* path_material, std::string const* curb_material, std::uint8_t* path_material_index, std::uint8_t* curb_material_index);
    engine::IntrusivePointer<FinalRenderStaticLODObject1> create_path_object(engine::JobState* job, CreationMeshBuilder* built);
    void mark_terrain_cells_of_park(PathEntry* entry);
    std::uint8_t default_path_material_index() const;
    std::uint8_t default_curb_material_index() const;
    bool has_hidden_terrain() const;
    bool tile_hidden(std::int32_t index) const;
    bool vertex_hidden(TerrainVertexPair const& pair) const;
    std::uint8_t resolve_path_material_index(std::uint8_t requested) const;
    std::uint8_t resolve_curb_material_index(std::uint8_t requested) const;
    void snap_arc_cursor(engine::Vector3<double>& cursor);

private:
    template <typename Add>
    static void load_materials(engine::JobState& job, engine::FilePath const& path, char const* list_tag, bool ignore_missing_file, Add add);
};

}
