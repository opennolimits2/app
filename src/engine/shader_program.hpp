#pragma once

#include "engine/color_channel_mask.hpp"
#include "engine/file_path.hpp"
#include "engine/flags.hpp"
#include "engine/shared_resource.hpp"
#include "engine/sort_order.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

struct JobState;
struct ShaderCore;
enum class AlphaType : std::uint8_t;

enum class ColorSource : std::uint8_t {
    constant = 0,
    constant_lighting = 1,
    standard_lighting = 2,
    bump_lighting = 3,
    wave = 4,
    vertex = 5,
    entity = 6,
};

enum class AlphaSource : std::uint8_t {
    constant = 0,
    wave = 1,
    vertex = 2,
    depth = 3,
    view_dot_normal = 4,
    position_dot_normal = 5,
    entity = 6,
    vertex_red = 7,
};

enum class WaveFunction : std::uint8_t {
    sine = 0,
    triangle = 1,
    square = 2,
    sawtooth = 3,
    inverse_sawtooth = 4,
    cosine = 5,
};

enum class BlendFactor : std::uint8_t {
    zero = 0,
    one = 1,
    source_color = 2,
    destination_color = 3,
    source_alpha = 4,
    destination_alpha = 5,
    one_minus_source_alpha = 6,
    one_minus_source_color = 7,
    one_minus_destination_alpha = 8,
    one_minus_destination_color = 9,
};

enum class TransparencyMode : std::uint8_t {
    opaque = 0,
    cutout = 1,
    transparency = 2,
    fade = 3,
    add = 4,
    custom = 5,
};

enum class CompareFunction : std::uint8_t {
    always = 0,
    equal = 1,
    less_equal = 2,
    less = 3,
    not_equal = 4,
    greater = 5,
    greater_equal = 6,
};

enum class WrapMode : std::uint8_t {
    standard = 0,
    repeat = 1,
    clamp = 2,
};

enum class TexUnitSource : std::uint8_t {
    none = 0,
    material_texture = 1,
    map = 2,
    map_sprite_lod = 3,
    animated_map = 4,
    color_map = 5,
    forward_tex_coord = 6,
    cube_map = 7,
    water_normal_map = 8,
    entity_video = 9,
    texture_handle = 10,
    entity = 11,
    engine_texture = 12,
    engine_texture_with_files = 13,
    radial_falloff = 14,
    object_texture = 15,
    screen_depth = 16,
};

enum class TcGen : std::uint8_t {
    base = 0,
    lightmap_coord = 1,
    third_coordinate = 2,
    fourth_coordinate = 3,
    vector = 4,
    environment = 5,
    reflection = 6,
    normal = 7,
    world_position = 8,
    z_feather = 9,
    z_feather_with_scale = 10,
    eye_normal = 11,
    color_map0 = 12,
    color_map1 = 13,
};

enum class BumpMode : std::uint8_t {
    none = 0,
    normal_gloss = 1,
    height_gloss = 2,
    normal_with_parallax = 3,
    height_with_parallax = 4,
};

enum class TextureColorSpace : std::uint8_t {
    automatic = 0,
    srgb = 1,
    linear_rgb = 2,
    linear_gray = 3,
};

enum class NormalMapChannels : std::uint8_t {
    rgb = 0,
    red_green = 1,
    red_alpha = 2,
    alpha_red = 3,
    world_rgb = 4,
    world_red_green = 5,
    world_red_alpha = 6,
};

enum class RenderPath : std::uint8_t {
    standard = 0,
    forward = 1,
    post_fx = 2,
    screen = 3,
    depth_only = 4,
    diffuse_decal = 5,
};

enum class DeformVerticesType : std::uint8_t {
    wave = 0,
    move = 1,
    autosprite = 2,
    autosprite2 = 3,
    autosprite3 = 4,
    rotate = 5,
    plant = 6,
    tree_it_tree = 9,
    tree_it_leaf = 10,
};

enum class TcModType : std::uint8_t {
    rotate = 0,
    scale = 1,
    scroll = 2,
    stretch = 3,
    transform = 4,
    turbulence = 5,
    dynamic_scroll = 6,
    object_scale = 7,
    object_offset = 8,
    clamp_s = 9,
    clamp = 10,
    clamp_t = 11,
};

struct TcModStage {
    std::array<float, 6> parameters{};
    TcModType type = TcModType::scroll;
    WaveFunction wave_function = WaveFunction::sine;

    void reset();
    void set_rotate(float degree_frequency);
    void set_scale(float scale_s, float scale_t);
    void set_scroll(float speed_s, float speed_t);
    void set_stretch(WaveFunction function, float base, float amplitude, float phase, float frequency);
    void set_transform(Vector3<float> const& a, Vector3<float> const& b);
    void set_turbulence(float spread, float amplitude, float phase, float frequency);
    void set_dynamic_scroll(float factor_s, float factor_t);
    void set_object_scale(Vector3<float> const& a, Vector3<float> const& b);
    void set_object_offset(Vector3<float> const& a, Vector3<float> const& b);
    void copy_from(TcModStage const& other);
    bool differs(TcModStage const& other) const;
};

struct DeformVerticesStage {
    DeformVerticesType type = DeformVerticesType::move;
    WaveFunction wave_function = WaveFunction::sine;
    std::array<float, 7> parameters{};

    void reset();
};

struct TexUnit {
    std::vector<FilePath> files;
    float animation_frequency = 0;
    float height_scale = 2.2f;
    float parallax_scale = 0.25f;
    std::int32_t source_value = 0;
    Vector3<float> tc_gen_s;
    Vector3<float> tc_gen_t;
    TcGen tc_gen = TcGen::base;
    std::array<TcModStage, 4> tc_mod_stages{};
    std::uint16_t texture_flags = 0;
    std::uint8_t tc_mod_stage_count = 0;
    TextureColorSpace internal_format = TextureColorSpace::automatic;
    NormalMapChannels normal_map_channels = NormalMapChannels::rgb;
    TexUnitSource source = TexUnitSource::none;
    WrapMode wrap_mode = WrapMode::standard;
    BumpMode bump_mode = BumpMode::none;

    void reset();
    void set_material_texture();
    void set_map(FilePath const& path);
    void set_map_sprite_lod(FilePath const& path);
    void set_animated_map(float frequency, std::vector<FilePath> const& paths);
    void set_color_map(std::int32_t color);
    void set_forward_tex_coord();
    void set_cube_map_file(FilePath const& path);
    void set_cube_map_faces(FilePath const& first, FilePath const& second, FilePath const& third, FilePath const& fourth,
                            FilePath const& fifth, FilePath const& sixth);
    void set_cube_map_files(std::vector<FilePath> const& paths);
    void set_water_normal_map();
    void set_entity(std::int32_t key);
    void set_texture_handle(std::int32_t handle);
    void set_engine_texture(std::int32_t texture);
    void set_engine_texture_with_files(std::int32_t texture);
    void set_screen_depth();
    void set_bump_normal_gloss();
    void set_bump_height_gloss(float scale);
    void set_bump_normal_with_parallax(float scale);
    void set_tc_gen(TcGen generation);
    void set_tc_gen_base();
    AlphaType detected_alpha_type(JobState& job) const;
    void set_tc_gen_lightmap_coord();
    void set_tc_gen_environment();
    void set_tc_gen_normal();
    void set_tc_gen_vector(Vector3<float> const& s, Vector3<float> const& t);
    void set_tc_gen_world_position(Vector3<float> const& s, Vector3<float> const& t);
    void set_tc_gen_color_map1();
    void get_tc_gen_s(Vector3<float>& s) const;
    void get_tc_gen_t(Vector3<float>& t) const;
    TcModStage* tc_mod_stage(std::int32_t index);
    TcModStage* add_tc_mod_stage();
    void set_tc_mod_stage(std::int32_t index, TcModStage const& stage);
    void remove_tc_mod_stage(std::int32_t index);
    void reset_tc_mod_stages();
    bool differs(TexUnit const& other) const;
    void copy_fields_from(TexUnit const& other);
};

enum class ShaderProgramOption : std::uint32_t {
    no_render = 0x1,
    alpha_shadow = 0x2,
    no_fog = 0x4,
    non_solid = 0x8,
    no_shadow_receive = 0x10,
    no_shadow_cast = 0x20,
    no_pixel_clip = 0x40,
    top_view_only = 0x80,
    occluder = 0x100,
    fake_water_sort = 0x200,
    sort_without_depth_write = 0x400,
    no_editor_render = 0x800,
    no_depth_write = 0x1000,
    diffuse = 0x2000,
    specular = 0x4000,
    shininess = 0x8000,
    custom_material = 0xe000,
    polygon_offset = 0x10000,
    mask_sun_with_vertex_alpha = 0x20000,
    reflection = 0x40000,
    bump_reflection = 0x80000,
    any_reflection = 0xc0000,
    reflection_affected_by_specular = 0x100000,
    z_feather = 0x200000,
    z_feather_autoscale = 0x400000,
    linear_shading = 0x800000,
    linear_rgb_to_gamma = 0x1000000,
    pbr_metallic_workflow = 0x2000000,
    specular_energy_conservation = 0x4000000,
    cloud_layer = 0x8000000,
    double_sided = 0x10000000,
    deferred_uses_program_depth_function = 0x20000000,
    alpha_test = 0x40000000,
};
}

template <>
inline constexpr bool is_flag_enum<engine::ShaderProgramOption> = true;

namespace engine {

struct ShaderProgram : SharedResource {
    ShaderProgram();
    ~ShaderProgram() override;

    std::array<FilePath, 4> footstep_sounds;
    ShaderProgramOption options{};
    std::uint32_t extended_options = 0;
    Vector3<float> diffuse_color;
    Vector3<float> specular_color;
    ColorChannelMask color_write_mask{};
    std::array<DeformVerticesStage, 3> deform_vertices_stages{};
    std::array<TexUnit, 4> tex_units;
    std::array<FilePath, 6> reflection_cube_map_faces;
    FilePath file_path;
    FilePath directory;
    std::string description;
    std::string shader_core;
    FilePath preview;
    FilePath fallback;
    Vector4<float> color_parameters;
    Vector4<float> alpha_parameters;
    float alpha_reference = 0;
    float z_feather_fade_distance = 0;
    float metallic = 0;
    float roughness = 0;
    float shininess = 0;
    float fresnel_variable = 0;
    float fresnel_constant = 0;
    RenderPath render_path = RenderPath::standard;
    SortOrder sort_order = SortOrder::sort;
    CompareFunction depth_function = CompareFunction::less_equal;
    TransparencyMode transparency_mode = TransparencyMode::opaque;
    BlendFactor source_blend_factor = BlendFactor::one;
    BlendFactor destination_blend_factor = BlendFactor::zero;
    ColorSource color_source = ColorSource::constant;
    WaveFunction color_wave_function = WaveFunction::sine;
    AlphaSource alpha_source = AlphaSource::constant;
    WaveFunction alpha_wave_function = WaveFunction::sine;
    std::int8_t tex_unit_count = 0;
    std::int8_t deform_vertices_stage_count = 0;

    void reset();
    void reset_with_default_options();
    void shrink_to_fit();
    void reset_tex_units();
    void set_file_path(FilePath const& path);
    void set_directory(FilePath const& path);
    bool has_footstep_sounds() const;
    bool supports_instancing() const;
    void generate_default_shader_core(std::string& core) const;
    void set_constant_color(float red, float green, float blue);
    void set_constant_alpha(float alpha);
    void set_color_from_standard_lighting();
    void set_color_from_bump_lighting();
    void set_color_from_vertex();
    void set_alpha_from_vertex();
    void set_alpha(AlphaSource source, float parameter);
    void apply_alpha(float alpha);
    void clear_z_feather();
    void set_color_from_constant_lighting();
    void set_color_from_entity();
    void set_color_from_wave(WaveFunction function, float base, float amplitude, float phase, float frequency);
    void set_alpha_from_wave(WaveFunction function, float base, float amplitude, float phase, float frequency);
    void set_color_parameters(float first, float second, float third, float fourth);
    void set_alpha_parameters(float first, float second, float third, float fourth);
    void set_opaque();
    void set_cutout(float reference);
    void set_transparency();
    void set_fade();
    void set_add();
    void set_custom_blend(BlendFactor source, BlendFactor destination);
    void set_depth_function_always();
    void increment_tex_unit_count();
    void decrement_tex_unit_count();
    TexUnit* tex_unit(std::int32_t unit);
    TexUnit* add_tex_unit(std::int32_t* unit);
    void add_extra_texture_unit(std::int32_t& unit_index, std::int32_t texture);
    bool too_many_tex_units() const;
    void use_bump_lighting();
    void append_emission(std::int32_t emission_unit);
    void set_deform_vertices_stage_count(std::int32_t count);
    bool load(JobState& job_state, FilePath const& path);
    bool save(JobState& job_state, FilePath const& path);
    std::unique_ptr<ShaderCore> parse_shader_core(JobState& job, FilePath const& path, bool quiet, bool physically_based) const;
    std::shared_ptr<ShaderProgram> clone() const;
};

std::shared_ptr<ShaderProgram> make_shader_program();

bool parse_wave_function(std::string const& name, std::string const& text, WaveFunction& function);

}
