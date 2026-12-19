#include "engine/material.hpp"

#include "engine/allege.hpp"
#include "engine/alpha_mask.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/color.hpp"
#include "engine/foot_step_sound_setup.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/high_level_shader_program.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/material_extra_data.hpp"
#include "engine/material_shader.hpp"
#include "engine/shader_program.hpp"
#include "engine/shader_source.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::uint32_t MAXIMUM_SHININESS = 0x80;
constexpr std::uint32_t CLEARED_COLOR = 0xff000000;
constexpr std::uint32_t DEFAULT_COLOR = 0xff7f7f7f;
constexpr std::uint32_t surface_flags = 0x30000;
constexpr std::uint32_t program_flags = 0x1c00;
constexpr std::uint32_t non_solid_program_flag = 0x400;
constexpr std::uint32_t no_shadow_receive_program_flag = 0x800;
constexpr std::uint32_t alpha_shadow_program_flag = 0x1000;
constexpr Vector4<float> DEFAULT_SURFACE_PARAMETERS = {.x = 0, .y = 0, .z = 0, .w = 1};
constexpr std::uint32_t occluder_material_flag = 0x200;
constexpr std::uint8_t OPAQUE_ALPHA = 0xff;

}

MaterialExtraData& Material::extra_data_for_write() {
    if (extra_data == nullptr) {
        extra_data = std::make_unique<MaterialExtraData>();
    }
    return *extra_data;
}

void Material::resolve_texture(ShaderProgram const& program) {
    if (!has_flag(program.options, ShaderProgramOption::alpha_shadow) || program.tex_unit_count < 1) {
        return;
    }
    auto const& unit = program.tex_units[0];
    if (unit.source == TexUnitSource::material_texture) {
        resolved_texture.assign(texture);
        return;
    }
    if (unit.source == TexUnitSource::map && unit.files.size() == 1) {
        resolved_texture.assign(unit.files[0]);
    }
}

std::unique_ptr<MaterialTextures> make_material_textures() {
    return std::make_unique<MaterialTextures>();
}

IntrusivePointer<Material> Material::create() {
    return IntrusivePointer<Material>{new Material()};
}

IntrusivePointer<Material> Material::clone() const {
    auto* const created = new Material();
    IntrusivePointer<Material> result{created};
    created->name = name;
    created->flags = flags;
    if (textures != nullptr) {
        created->textures = std::make_unique<MaterialTextures>(*textures);
    }
    created->surface_parameters = surface_parameters;
    created->texture.assign(texture);
    created->color = color;
    created->alpha_mask.assign(alpha_mask);
    if (shader_program.get() != nullptr) {
        created->shader_program = shader_program.get()->clone();
    }
    if (foot_step_sounds.get() != nullptr) {
        created->foot_step_sounds = foot_step_sounds;
    }
    if (extra_data != nullptr) {
        created->extra_data = extra_data->clone();
    }
    if (shader_source != nullptr) {
        created->shader_source = std::make_unique<ShaderSource>(*shader_source);
    }
    return result;
}

Material::Material() {
    reset();
}

Material::~Material() = default;

void Material::clear() {
    name.clear();
    color = CLEARED_COLOR;
    surface_parameters = {};
    if (extra_data != nullptr) {
        extra_data->render_cache.reset();
    }
    foot_step_sounds.reset();
    set_shader_program(std::shared_ptr<ShaderProgram>{});
    alpha_mask.clear();
    shader_source.reset();
    extra_data.reset();
    textures.reset();
    texture.clear();
    flags = 0;
}

void Material::reset() {
    clear();
    color = DEFAULT_COLOR;
    flags &= ~surface_flags;
    surface_parameters = DEFAULT_SURFACE_PARAMETERS;
}

bool Material::matches(Material const& other) const {
    if (name != other.name) {
        return false;
    }
    if (color != other.color) {
        return false;
    }
    if (surface_parameters.x != other.surface_parameters.x) {
        return false;
    }
    if (surface_parameters.y != other.surface_parameters.y) {
        return false;
    }
    if (surface_parameters.z != other.surface_parameters.z) {
        return false;
    }
    return surface_parameters.w == other.surface_parameters.w;
}

void Material::set_shader_program(std::shared_ptr<ShaderProgram> const& program) {
    shader_program = program;
    resolved_texture.clear();
    auto const* const assigned = program.get();
    if (assigned == nullptr) {
        return;
    }
    auto const options = assigned->options;
    flags = (flags & ~program_flags) | (has_flag(options, ShaderProgramOption::non_solid) ? non_solid_program_flag : 0u) |
            (has_flag(options, ShaderProgramOption::no_shadow_receive) ? no_shadow_receive_program_flag : 0u) |
            (has_flag(options, ShaderProgramOption::alpha_shadow) ? alpha_shadow_program_flag : 0u);
    resolve_texture(*assigned);
    if (!program->has_footstep_sounds()) {
        return;
    }
    auto const sounds = foot_step_sound_setup(FOOT_STEP_SOUND_COUNT, program->footstep_sounds.data());
    if (sounds != nullptr) {
        foot_step_sounds = sounds;
    }
}

void Material::set_shader_source(ShaderSource const& source) {
    if (shader_source != nullptr) {
        shader_source->text = source.text;
        shader_source->path.assign(source.path);
        return;
    }
    shader_source = std::make_unique<ShaderSource>(source);
}

void Material::set_shader_source_moved(ShaderSource& source) {
    if (shader_source != nullptr) {
        shader_source->text = std::move(source.text);
        shader_source->path.assign_moved(source.path);
        return;
    }
    shader_source = std::make_unique<ShaderSource>(ShaderSource{.text = std::move(source.text), .path = std::move(source.path)});
}

void Material::set_high_level_program(HighLevelShaderDescription* program) {
    auto* const reference = program != nullptr ? program : nullptr;
    if (extra_data == nullptr) {
        if (reference == nullptr) {
            return;
        }
        extra_data = std::make_unique<MaterialExtraData>();
        extra_data->high_level_program = IntrusivePointer<HighLevelShaderDescription>::retained(reference);
        return;
    }
    if (extra_data->high_level_program.get() == reference) {
        return;
    }
    extra_data->high_level_program = IntrusivePointer<HighLevelShaderDescription>::retained(reference);
}

void Material::set_specular(std::uint32_t specular_color, std::uint32_t shininess) {
    surface_parameters.x = static_cast<float>(specular_color & 0xff);
    surface_parameters.y = static_cast<float>((specular_color >> 8) & 0xff);
    flags &= ~surface_flags;
    surface_parameters.z = static_cast<float>((specular_color >> 16) & 0xff);
    surface_parameters.w = static_cast<float>(shininess < MAXIMUM_SHININESS ? shininess : MAXIMUM_SHININESS);
}

void Material::shrink_to_fit() {
    name.shrink_to_fit();
    if (textures != nullptr) {
        textures->shrink_to_fit();
    }
    texture.text.shrink_to_fit();
    if (extra_data != nullptr) {
        extra_data->textures.shrink_to_fit();
        extra_data->vectors.shrink_to_fit();
    }
    resolved_texture.text.shrink_to_fit();
    if (shader_program != nullptr) {
        shader_program->shrink_to_fit();
    }
}

void Material::set_name(std::string const& value) {
    name = value;
}

void Material::set_name_text(char const* value) {
    name.assign(value);
}

void Material::set_texture(FilePath const& path) {
    texture.assign(path);
    if (extra_data != nullptr) {
        extra_data->main_texture_index = -1;
    }
}

void Material::set_texture_moved(FilePath& path) {
    texture.swap(path);
    if (extra_data != nullptr) {
        extra_data->main_texture_index = -1;
    }
}

void Material::set_textures(std::unique_ptr<MaterialTextures>& source) {
    textures = std::move(source);
}

std::uint32_t Material::specular_color() const {
    PackedColor color;
    color.set_red(static_cast<std::uint8_t>(static_cast<std::int32_t>(surface_parameters.x)));
    color.set_green(static_cast<std::uint8_t>(static_cast<std::int32_t>(surface_parameters.y)));
    color.set_blue(static_cast<std::uint8_t>(static_cast<std::int32_t>(surface_parameters.z)));
    color.set_alpha(OPAQUE_ALPHA);
    return color.channels;
}

FilePath Material::source_path() const {
    if (shader_source != nullptr && !shader_source->text.empty()) {
        return shader_source->path;
    }
    if (shader_program != nullptr) {
        return shader_program->file_path;
    }
    return {};
}

std::int32_t Material::shininess() const {
    return static_cast<std::int32_t>(surface_parameters.w);
}

bool Material::is_occluder() const {
    if (shader_program == nullptr) {
        return (flags & occluder_material_flag) != 0;
    }
    return has_flag(shader_program->options, ShaderProgramOption::occluder);
}

std::int32_t Material::main_texture_index() const {
    if (extra_data == nullptr) {
        return -1;
    }
    return extra_data->main_texture_index;
}

void Material::set_main_texture_index(std::int32_t index) {
    texture.clear();
    if (index < 0 && extra_data == nullptr) {
        return;
    }
    extra_data_for_write().main_texture_index = index < 0 ? -1 : index;
}

std::size_t Material::extra_texture_count() const {
    if (extra_data == nullptr) {
        return 0;
    }
    return extra_data->textures.size();
}

std::shared_ptr<Texture> const* Material::extra_texture(std::size_t index) const {
    ASSERT(extra_data != nullptr);
    auto const count = extra_data->textures.size();
    ASSERT_VECTOR_INDEX(index, count);
    return &extra_data->textures[index];
}

void Material::reserve_extra_textures(std::size_t count) {
    extra_data_for_write().textures.reserve(count);
}

bool Material::has_extra_texture(std::int32_t index) const {
    if (index < 0 || extra_texture_count() <= static_cast<std::uint32_t>(index)) {
        return false;
    }
    return extra_texture(static_cast<std::size_t>(index))->get() != nullptr;
}

void Material::clear_texture_references(bool include_texture) {
    if (include_texture) {
        FilePath cleared_texture;
        set_texture_moved(cleared_texture);
        if (textures != nullptr) {
            FilePath reflection;
            textures->set_reflection_map(reflection);
        }
    }
    auto* const texture_set = textures.get();
    if (texture_set == nullptr) {
        return;
    }
    FilePath plain_bump;
    texture_set->set_plain_bump_map(plain_bump);
    FilePath metallic_roughness;
    texture_set->set_metallic_roughness_map(metallic_roughness);
    FilePath emission;
    texture_set->set_emission_map(emission);
}

std::size_t Material::add_extra_texture(std::shared_ptr<Texture> texture) {
    auto& textures = extra_data_for_write().textures;
    ASSERT(textures.size() < INT32_MAX - 1);
    auto const index = textures.size();
    textures.push_back(std::move(texture));
    return index;
}

void Material::reserve_extra_vectors(std::size_t count) {
    extra_data_for_write().vectors.reserve(count);
}

void Material::add_extra_vector(Vector4<float> const& vector) {
    extra_data_for_write().vectors.emplace_back(vector);
}

std::size_t Material::extra_vector_count() const {
    if (extra_data == nullptr) {
        return 0;
    }
    return extra_data->vectors.size();
}

Vector4<float> Material::extra_vector(std::size_t index) const {
    ASSERT(extra_data != nullptr);
    auto const count = extra_data->vectors.size();
    ASSERT_VECTOR_INDEX(index, count);
    return extra_data->vectors[index];
}

RefObject* Material::lightmap() const {
    if (extra_data == nullptr) {
        return nullptr;
    }
    return extra_data->render_cache.get();
}

void Material::set_lightmap(RefObject* replacement) {
    if (replacement == nullptr) {
        if (extra_data == nullptr) {
            return;
        }
        extra_data->render_cache.reset();
        return;
    }
    if (extra_data == nullptr) {
        extra_data = std::make_unique<MaterialExtraData>();
    }
    if (extra_data->render_cache.get() == replacement) {
        return;
    }
    extra_data->render_cache = IntrusivePointer<RefObject>::retained(replacement);
}

namespace {
constexpr std::uint32_t alpha_mask_flag = 0x1000;
}

void Material::load_alpha_mask(JobState& job, FilePath const& base_path) {
    alpha_mask.clear();
    if ((flags & alpha_mask_flag) == 0) {
        return;
    }
    if (resolved_texture.text.empty()) {
        return;
    }
    FilePath resolved;
    base_path.resolve_relative(resolved_texture, resolved);
    if (!job.is_failed_file(resolved)) {
        auto const bitmap = load_bitmap(job, resolved);
        if (bitmap.get() != nullptr) {
            alpha_mask.assign_from_bitmap(bitmap.get());
        }
    }
}

HighLevelShaderProgram* Material::high_level_program() const {
    if (extra_data == nullptr) {
        return nullptr;
    }
    return extra_data->high_level_program.get();
}
}
