#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/dbo_format.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct Bitmap;
struct File;
struct JobState;
struct MainView;
struct Model;
struct MeshBase;
struct ModelLoader;
struct RendererContext;
struct ShaderProgram;
struct StandardMesh;
enum class DeformVerticesType : std::uint8_t;
}

namespace nolimits {
struct NLSceneObject;
struct SceneObjectInstance;

enum class TreeToolMode {
    tree_it,
    nl2sco,
};

enum class TreeToolLightingMode {
    automatic,
    simple,
    basic,
    bump,
};

struct TreeToolSettings {
    TreeToolMode mode = TreeToolMode::nl2sco;
    bool collision_detection = true;
    bool leaf_texture_wrap = false;
    bool dx_normal_map = true;
    bool keep_current_lods = false;
    bool fix_simple_lighting_normals = true;
    bool auto_plant = false;
    bool generate_sprite = true;
    bool generate_sprite_normal_map = true;
    bool subsurface_scattering = true;
    bool recompute_normals = false;
    bool with_top_view = false;
    bool alpha_blending = false;
    float alpha_threshold = 0.25f;
    float ambient_scale = 0.0f;
    float ambient_bias = 1.0f;
    float scale = 0.0254f;
    float occlusion_scale = 1.0f;
    float occlusion_threshold = 0.0f;
    float fix_simple_lighting_normals_strength = 0.18f;
    std::int32_t super_sampling = 1;
    std::int32_t occlusion_ray_count = 30;
    TreeToolLightingMode lighting_mode = TreeToolLightingMode::simple;
    std::int32_t leaf_color_set = 0;
    std::int32_t stem_color_set = 0;
    std::int32_t sprite_resolution = 5;
    std::array<engine::FilePath, 3> lod_paths;
    engine::FilePath output_folder;
    engine::FilePath setup_path;
};

struct TreeItLod;
struct TreeItSpriteFiles;

struct TreeToolCopyList {
    engine::FilePath source_directory;
    engine::FilePath target_directory;
    std::vector<engine::FilePath> files;

    bool add(engine::FilePath const& file);
    void add_material_textures(engine::JobState& job, engine::FilePath const& material_path);
    void copy();
};

struct TreeTool {
    TreeToolSettings settings;
    std::string title;

    explicit TreeTool(std::string const& title_text);
    std::int32_t validate_lods();
    std::string make_sprite_material_name(TreeItLod* lods, std::int32_t count);
    bool classify_materials(TreeItLod* lod);
    void randomize_leaf_colors(TreeItLod* lod);
    bool process_mesh(TreeItLod* lod, TreeItLod* lods, engine::StandardMesh* mesh, std::int32_t lod_index);
    bool process_lod_meshes(TreeItLod* lod, TreeItLod* lods, std::int32_t lod_index);
    void use_tool();
    engine::FilePath generate_nl2sco(engine::JobState* job, bool without_sprites, TreeItLod* lods, std::int32_t lod_count, engine::FilePath* output_paths,
                                   engine::FilePath* sprite_model, engine::FilePath* sprite_material, std::string* sprite_name, TreeToolCopyList* copies);
    TreeItSpriteFiles generate_sprites(engine::JobState* job, engine::FilePath* nl2sco_path, engine::FilePath* base_path, std::string* mesh_name,
                                       std::string* sprite_name);
    void report_message(char const* text);

private:
    struct MaterialTriangles {
        std::vector<std::int32_t> triangles;
        std::vector<std::int32_t> vertices;
    };

    static bool contains_name(std::vector<std::string> const& names, std::string const& name);
    static bool tree_it_paths_differ(engine::FilePath const& first, engine::FilePath const& second);
    static void recompute_tree_it_normals(engine::StandardMesh* mesh, engine::RefObject* material);
    static MaterialTriangles collect_material_triangles(engine::StandardMesh* mesh, engine::RefObject* material, std::int32_t entry_total);
    static bool material_is_used(engine::Model* model, engine::RefObject* material);
    static bool check_tree_it_lod_compatibility(engine::JobState* job, TreeItLod* lods, std::int32_t count);
    static std::string lowered_extension(engine::FilePath const& path);
    static void relocate_to_folder(engine::FilePath& path, engine::FilePath const& source_directory, engine::FilePath const& target_directory);
    static void set_deform_stage(engine::ShaderProgram* program, engine::DeformVerticesType type, float distance);
    bool output_folder_accepted();
    std::int32_t load_kept_lods(engine::JobState& job, TreeItLod* lods);
    void collect_scene_object_files(engine::JobState& job, TreeItLod* lod, TreeToolCopyList* copies);
    engine::FilePath resolve_texture(engine::FilePath const& texture, engine::FilePath const& source_directory, TreeToolCopyList* copies) const;
    void generate_from_nl2sco(engine::JobState& job, std::int32_t lod_count, std::array<engine::FilePath, 3> const& output_paths,
                              std::string* mesh_name, std::string* sprite_name, TreeToolCopyList* copies);
};

struct TreeItMaterial {
    engine::IntrusivePointer<engine::RefObject> material;
    bool is_leaf = false;
    bool is_double_sided = false;
    bool has_cull_info = false;
    bool made_double_sided = false;
    bool has_vertex_color = false;
    bool uniform_vertex_color = false;
    bool neutral_vertex_color = false;
    bool is_used = false;
    std::uint32_t vertex_color = 0;
};

struct TreeItSpriteFiles {
    engine::FilePath model;
    engine::FilePath material;
};

enum class SpriteFacing {
    positive_x,
    negative_x,
    positive_z,
    negative_z,
};

engine::AxisAlignedBoundingBox compute_tree_it_instance_bounds(SceneObjectInstance const* instance, std::int32_t rotation_count);
void add_tree_it_sprite_quad(engine::StandardMesh* mesh, SpriteFacing orientation, std::int32_t mirrored, engine::RefObject* material,
                             float first_minimum, float first_maximum, float second_minimum, float second_maximum, float plane,
                             float scale, float texture_extent);
bool render_tree_it_sprite_tile(TreeTool const* tool, engine::JobState* job, engine::RendererContext* context, engine::MainView* g_buffer,
                                std::int32_t top_view, engine::Vector3<float> const* center, SceneObjectInstance* instance,
                                engine::Bitmap* sprite_bitmap, engine::Bitmap* normal_bitmap, engine::gui::Size tile_size,
                                engine::gui::Point tile_offset, float angle, float radius, float vertical_radius);

}
