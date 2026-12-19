#pragma once

#include "engine/file_path.hpp"
#include "engine/flags.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/pixel_format.hpp"
#include "engine/ref_object.hpp"
#include "engine/shader_flag.hpp"
#include "engine/texture_flag.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "engine/alpha_mask.hpp"
#include "engine/shader_source.hpp"
#include "engine/material_extra_data.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

struct FootStepSoundSetup;
struct HighLevelShaderDescription;
struct Bitmap;
struct JobState;
struct Shader;
struct ShaderDefineSet;
struct ShaderProgram;
struct Texture;
struct TextureLoadOptions;

enum class BumpMapOption : std::uint8_t {
    height_map = 0x1,
    red_green_normal_map = 0x2,
};
}

template <>
inline constexpr bool is_flag_enum<engine::BumpMapOption> = true;

namespace engine {

struct MaterialTextures {
    FilePath reflection_map;
    FilePath bump_map;
    FilePath metallic_roughness_map;
    FilePath ambient_occlusion_map;
    FilePath emission_map;
    float bump_height_scale = 0;
    std::int32_t bump_map_extra_data = -1;
    std::int32_t metallic_roughness_map_extra_data = -1;
    std::int32_t ambient_occlusion_map_extra_data = -1;
    std::int32_t emission_map_extra_data = -1;
    BumpMapOption bump_map_options{};
    std::uint8_t reflection_strength = 0;

    void set_bump_map(FilePath const& map, float height_scale);
    void set_reflection_map(FilePath const& map);
    void set_plain_bump_map(FilePath const& map);
    void set_plain_bump_map_extra_data(std::int32_t index);
    void set_metallic_roughness_map(FilePath const& map);
    void set_metallic_roughness_map_extra_data(std::int32_t index);
    void set_ambient_occlusion_map(FilePath const& map);
    void set_ambient_occlusion_map_extra_data(std::int32_t index);
    void set_emission_map(FilePath const& map);
    void set_emission_map_extra_data(std::int32_t index);
    void shrink_to_fit();
};

struct Material : RefObject {
    Material();
    ~Material() override;

    std::string name;
    Vector4<float> surface_parameters;
    std::unique_ptr<ShaderSource> shader_source;
    FilePath resolved_texture;
    FilePath texture;
    AlphaMask alpha_mask;
    std::shared_ptr<ShaderProgram> shader_program;
    std::unique_ptr<MaterialTextures> textures;
    std::shared_ptr<FootStepSoundSetup> foot_step_sounds;
    std::unique_ptr<MaterialExtraData> extra_data;
    std::uint32_t color = 0;
    std::uint32_t flags = 0;

    static IntrusivePointer<Material> create();
    IntrusivePointer<Material> clone() const;
    void load_alpha_mask(JobState& job, FilePath const& base_path);
    void clear();
    void reset();
    bool matches(Material const& other) const;
    void set_shader_program(std::shared_ptr<ShaderProgram> const& program);
    void set_shader_source(ShaderSource const& source);
    void set_shader_source_moved(ShaderSource& source);
    void set_high_level_program(HighLevelShaderDescription* program);
    void set_specular(std::uint32_t specular_color, std::uint32_t shininess);
    void shrink_to_fit();
    void set_name(std::string const& value);
    void set_name_text(char const* value);
    void set_texture(FilePath const& path);
    void set_texture_moved(FilePath& path);
    void set_textures(std::unique_ptr<MaterialTextures>& source);
    HighLevelShaderDescription* high_level_program() const;
    FilePath source_path() const;
    std::uint32_t specular_color() const;
    std::int32_t shininess() const;
    bool is_occluder() const;
    RefObject* lightmap() const;
    void set_lightmap(RefObject* lightmap);
    std::int32_t main_texture_index() const;
    void set_main_texture_index(std::int32_t index);
    std::size_t extra_texture_count() const;
    std::shared_ptr<Texture> const* extra_texture(std::size_t index) const;
    bool has_extra_texture(std::int32_t index) const;
    void clear_texture_references(bool include_texture);
    void reserve_extra_textures(std::size_t count);
    std::size_t add_extra_texture(std::shared_ptr<Texture> texture);
    void reserve_extra_vectors(std::size_t count);
    void add_extra_vector(Vector4<float> const& vector);
    std::size_t extra_vector_count() const;
    Vector4<float> extra_vector(std::size_t index) const;
    MaterialExtraData& extra_data_for_write();
    void resolve_texture(ShaderProgram const& program);
};

std::unique_ptr<MaterialTextures> make_material_textures();

std::shared_ptr<FootStepSoundSetup> foot_step_sound_setup(std::int32_t count, FilePath const* sounds);

std::shared_ptr<Shader> create_material_shader(JobState& job, Material* material, FilePath const& directory, ShaderDefineSet const* defines,
                                               ShaderFlag* flags, std::int32_t maximum_bone_count);
ShaderSource load_shader_source(JobState& job, FilePath const& path, ShaderDefineSet const* defines);
std::shared_ptr<Texture> load_texture(JobState& job, FilePath const& path, PixelFormat type, TextureFlag* flags, TextureLoadOptions const* options);
std::shared_ptr<Texture> create_rotation_disc_texture(std::int32_t width, std::int32_t height, float minimum_angle, float maximum_angle);

}
