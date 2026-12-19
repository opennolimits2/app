#include "nolimits/material_cache.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/foot_step_sound_setup.hpp"
#include "engine/shader_program.hpp"
#include "engine/text_format.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/material_texture_path.hpp"
#include "nolimits/paths.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace nolimits {
namespace {
constexpr std::uint32_t unpainted_tie_flag_mask = 0x45;
constexpr std::uint32_t unpainted_tie_flag_bit = 0x8;
constexpr std::uint32_t OPAQUE_ALPHA_MASK = 0xff000000;
constexpr std::uint32_t LOWEST_SPECULAR_CHANNEL = 0xb2;
constexpr std::uint32_t STRONG_SHININESS = 0x4d;
constexpr std::uint32_t surface_option_mask = 0xfffcffff;
constexpr std::uint32_t surface_option_bit = 0x10000;
constexpr std::uint32_t workflow_extended_program_options = 0x40;
constexpr std::array<float, 6> COLORED_FRESNEL_VARIABLES = {0.5f, 0.5f, 0.45f, 0.45f, 0.45f, 0.75f};
constexpr std::uint32_t reflective_option = 0x1;
constexpr std::uint32_t shiny_option = 0x4;
constexpr std::uint32_t double_sided_option = 0x20;
constexpr std::uint32_t reflective_material_flag = 0x100;
constexpr std::uint32_t shiny_material_flag = 0x400;
constexpr std::uint32_t double_sided_material_flag = 0x80000;
constexpr std::uint16_t color_key_flag_mask = 0x25;
constexpr std::uint16_t autometal_key_flag_mask = 0x5;
constexpr std::uint32_t autometal_reflective_material_flag = 0x2000;
constexpr std::uint32_t cached_material_flag = 0x40000;
constexpr std::uint32_t cached_double_sided_flags = 0xc0000;
constexpr std::uint32_t file_option_base = 0x1c;
constexpr std::uint32_t file_option_mask = 0x2;

void assign_metal_sounds(engine::Material& material) {
    engine::FilePath const directory("base:data/sounds/walk");
    assign_material_foot_step_sounds(material, directory, "metal%d.wav");
}

void assign_wood_sounds(engine::Material& material) {
    engine::FilePath const directory("base:data/sounds/walk");
    assign_material_foot_step_sounds(material, directory, "wood%d.wav");
}

void attach_default_program(engine::Material& material, std::uint32_t index) {
    auto program = engine::make_shader_program();
    if ((material.flags & surface_option_bit) == 0) {
        program->options |= engine::ShaderProgramOption::linear_shading;
        program->set_color_from_standard_lighting();
        program->fresnel_variable = index < COLORED_FRESNEL_VARIABLES.size() ? COLORED_FRESNEL_VARIABLES[index] : 0.45f;
        program->fresnel_constant = -0.05f;
        program->options |= engine::ShaderProgramOption::reflection;
    } else {
        program->options |= engine::ShaderProgramOption::linear_shading | engine::ShaderProgramOption::reflection;
        program->set_color_from_standard_lighting();
        program->options |= engine::ShaderProgramOption::pbr_metallic_workflow;
        program->extended_options |= workflow_extended_program_options;
        program->metallic = material.surface_parameters.x;
        program->roughness = material.surface_parameters.y;
    }
    material.set_shader_program(program);
}

void set_surface_option(engine::Material& material) {
    material.flags = (material.flags & surface_option_mask) | surface_option_bit;
}

void assign_texture(engine::FilePath& cached, engine::FilePath& requested, char const* text) {
    if (text == nullptr) {
        return;
    }
    cached.assign_text(text);
    requested.assign(cached);
}
}

void assign_material_foot_step_sounds(engine::Material& material, engine::FilePath const& directory, char const* file_pattern) {
    std::array<engine::FilePath, engine::FOOT_STEP_SOUND_COUNT> paths;
    std::string text;
    for (std::int32_t index = 0; index < engine::FOOT_STEP_SOUND_COUNT; ++index) {
        engine::format_text(text, file_pattern, index + 1);
        paths[static_cast<std::size_t>(index)].assign(directory);
        paths[static_cast<std::size_t>(index)].append_component(text.c_str());
    }
    auto const sounds = engine::foot_step_sound_setup(engine::FOOT_STEP_SOUND_COUNT, paths.data());
    if (sounds != nullptr) {
        material.foot_step_sounds = sounds;
    }
}

engine::IntrusivePointer<engine::Material> colored_material(void*, std::uint32_t index, std::uint32_t color) {
    auto result = engine::Material::create();
    auto& material = *result.get();
    std::uint32_t specular_color = OPAQUE_ALPHA_MASK;
    std::uint32_t shininess = 1;
    switch (index) {
    case 0:
        material.color = color | OPAQUE_ALPHA_MASK;
        material.set_specular(0xffb2b2b2, STRONG_SHININESS);
        assign_metal_sounds(material);
        return result;
    case 1:
        material.color = color | OPAQUE_ALPHA_MASK;
        material.set_specular(0xffffffff, STRONG_SHININESS);
        assign_metal_sounds(material);
        return result;
    case 2:
        material.color = color | OPAQUE_ALPHA_MASK;
        set_surface_option(material);
        material.surface_parameters = {0.0f, 0.48f, 0.0f, 0.0f};
        assign_metal_sounds(material);
        return result;
    case 3:
        material.color = color | OPAQUE_ALPHA_MASK;
        set_surface_option(material);
        material.surface_parameters = {0.0f, 0.5f, 0.0f, 0.0f};
        assign_metal_sounds(material);
        return result;
    case 4:
        material.color = color | OPAQUE_ALPHA_MASK;
        set_surface_option(material);
        material.surface_parameters = {0.0f, 0.52f, 0.0f, 0.0f};
        assign_metal_sounds(material);
        return result;
    case 5: {
        material.color = color | OPAQUE_ALPHA_MASK;
        auto const red = color & 0xff;
        auto const green = (color >> 8) & 0xff;
        auto const blue = (color >> 16) & 0xff;
        auto const lifted_red = red > LOWEST_SPECULAR_CHANNEL ? red : LOWEST_SPECULAR_CHANNEL;
        auto const lifted_green = green > LOWEST_SPECULAR_CHANNEL ? green : LOWEST_SPECULAR_CHANNEL;
        auto const lifted_blue = blue > LOWEST_SPECULAR_CHANNEL ? blue : LOWEST_SPECULAR_CHANNEL;
        material.set_specular((lifted_green << 8 | lifted_blue << 16 | lifted_red) | OPAQUE_ALPHA_MASK, 0x32);
        assign_wood_sounds(material);
        return result;
    }
    case 6:
        material.color = color | OPAQUE_ALPHA_MASK;
        material.set_specular(OPAQUE_ALPHA_MASK, 1);
        assign_wood_sounds(material);
        return result;
    case 7:
    case 10:
        specular_color = 0xffb2b2b2;
        shininess = STRONG_SHININESS;
        break;
    case 8:
    case 11:
        specular_color = 0xffffffff;
        shininess = STRONG_SHININESS;
        break;
    case 12:
        specular_color = 0xffffffff;
        shininess = 0x14;
        break;
    case 14:
        material.color = color | OPAQUE_ALPHA_MASK;
        set_surface_option(material);
        material.surface_parameters = {0.0f, 0.9f, 0.0f, 0.0f};
        return result;
    default:
        break;
    }
    material.color = color | OPAQUE_ALPHA_MASK;
    material.set_specular(specular_color, shininess);
    return result;
}

engine::IntrusivePointer<engine::Material> flagged_colored_material(void* unused_owner, std::uint32_t index, std::uint32_t color,
                                                            std::uint16_t const* flags) {
    auto result = colored_material(unused_owner, index, color);
    if (index != 6 && index != 9 && index != 10 && index != 11) {
        attach_default_program(*result.get(), index);
    }
    apply_material_option_flags(*result.get(), *flags);
    return result;
}

void apply_material_option_flags(engine::Material& material, std::uint16_t options) {
    if ((options & reflective_option) != 0) {
        material.flags |= reflective_material_flag;
        if (auto* const program = material.shader_program.get(); program != nullptr) {
            program->options |= engine::ShaderProgramOption::mask_sun_with_vertex_alpha;
        }
    }
    if ((options & shiny_option) != 0) {
        material.flags |= shiny_material_flag;
        if (auto* const program = material.shader_program.get(); program != nullptr) {
            program->options |= engine::ShaderProgramOption::non_solid;
        }
    }
    if ((options & double_sided_option) != 0) {
        material.flags |= double_sided_material_flag;
    }
}

engine::IntrusivePointer<engine::RefObject> cached_colored_material(void* material_cache, void*, std::uint8_t wear_index, std::uint32_t color,
                                                            std::uint16_t const* flags) {
    auto& table = *static_cast<PathTable*>(material_cache);
    auto const requested_flags = *flags;
    std::uint16_t const key_flags = requested_flags & color_key_flag_mask;
    for (auto* entry = table.entries.data(); entry != table.entries.data() + table.entries.size(); ++entry) {
        auto const* const key = entry->color_key.get();
        if (key == nullptr || key->wear_index != wear_index || key->color != color || key->flags != key_flags) {
            continue;
        }
        return entry->material;
    }
    auto& entry = table.append_empty_entry();
    entry.color_key = std::make_unique<MaterialCacheColorKey>(MaterialCacheColorKey{.color = color, .flags = key_flags, .wear_index = wear_index});
    auto fresh_flags = key_flags;
    auto* const material = flagged_colored_material(nullptr, wear_index, color, &fresh_flags).release_ownership();
    entry.material.reset(material);
    material->flags |= (requested_flags & double_sided_option) == 0 ? cached_material_flag : cached_double_sided_flags;
    material->shrink_to_fit();
    return entry.material;
}

engine::IntrusivePointer<engine::RefObject> cached_autometal_color_material(void* material_cache, void*, std::uint32_t color, std::uint16_t const* flags) {
    auto& table = *static_cast<PathTable*>(material_cache);
    auto const requested_flags = *flags;
    std::uint16_t const key_flags = requested_flags & autometal_key_flag_mask;
    engine::PackedColor opaque_color{.channels = color};
    opaque_color.set_alpha(0xff);
    for (auto* entry = table.entries.data(); entry != table.entries.data() + table.entries.size(); ++entry) {
        auto const* const key = entry->autometal_color_key.get();
        if (key == nullptr || key->color != opaque_color.channels || key->flags != key_flags) {
            continue;
        }
        return entry->material;
    }
    auto& entry = table.append_empty_entry();
    entry.autometal_color_key = std::make_unique<MaterialCacheColorKey>(MaterialCacheColorKey{.color = opaque_color.channels, .flags = key_flags});
    auto* const created = new engine::Material();
    entry.material.reset(created);
    auto& material = *created;
    material.color = opaque_color.channels;
    material.flags |= cached_material_flag;
    material.set_name_text("AUTOMETAL");
    if ((requested_flags & reflective_option) != 0) {
        material.flags |= autometal_reflective_material_flag;
    }
    if ((requested_flags & shiny_option) != 0) {
        material.flags |= shiny_material_flag;
    }
    material.shrink_to_fit();
    return entry.material;
}

engine::IntrusivePointer<engine::RefObject> cached_autometal_material(void* material_cache, void*, std::uint16_t const* flags) {
    auto& table = *static_cast<PathTable*>(material_cache);
    auto const requested_flags = *flags;
    std::uint16_t const key_flags = requested_flags & autometal_key_flag_mask;
    for (auto* entry = table.entries.data(); entry != table.entries.data() + table.entries.size(); ++entry) {
        auto const* const key = entry->autometal_flags_key.get();
        if (key == nullptr || *key != key_flags) {
            continue;
        }
        return entry->material;
    }
    auto& entry = table.append_empty_entry();
    entry.autometal_flags_key = std::make_unique<std::uint16_t>(key_flags);
    auto* const created = new engine::Material();
    entry.material.reset(created);
    auto& material = *created;
    material.color = 0xffffffff;
    material.flags |= cached_material_flag;
    material.set_name_text("AUTONOPAINTMETAL");
    if ((requested_flags & reflective_option) != 0) {
        material.flags |= autometal_reflective_material_flag;
    }
    if ((requested_flags & shiny_option) != 0) {
        material.flags |= shiny_material_flag;
    }
    material.shrink_to_fit();
    return entry.material;
}

engine::IntrusivePointer<engine::RefObject> cached_file_material(void* material_cache, void* material_loader,
                                                         std::shared_ptr<engine::Texture> const& fallback, MaterialTexturePath const* texture,
                                                         std::uint16_t const* flags) {
    auto& table = *static_cast<PathTable*>(material_cache);
    for (auto* entry = table.entries.data(); entry != table.entries.data() + table.entries.size(); ++entry) {
        auto const* const key = entry->file_key.get();
        if (key == nullptr || !key->matches(*texture, *flags, fallback)) {
            continue;
        }
        return entry->material;
    }
    auto& entry = table.append_empty_entry();
    entry.file_key = std::make_unique<MaterialCacheFileKey>();
    auto* const created_key = entry.file_key.get();
    created_key->fallback = fallback;
    created_key->path.assign(texture->path);
    created_key->color = texture->color;
    created_key->adjusted_color = texture->adjusted_color;
    created_key->surface_type = texture->surface_type;
    created_key->wear_index = texture->wear_index;
    created_key->texture_group = texture->texture_group;
    created_key->flags = *flags;
    std::uint32_t const options = ((*flags >> 2) & file_option_mask) | file_option_base;
    auto const flag_copy = *flags;
    entry.material = texture->loaded_file_material(material_loader, fallback, options, flag_copy);
    auto& material = static_cast<engine::Material&>(*entry.material);
    material.flags |= cached_material_flag;
    material.shrink_to_fit();
    return entry.material;
}

engine::IntrusivePointer<engine::RefObject> cached_unpainted_tie_material(void* material_cache, void* material_loader, std::uint16_t const* flags,
                                                                  WearType wear) {
    auto texture = unpainted_tie_texture_path(wear);
    std::uint16_t const material_flags = (*flags & unpainted_tie_flag_mask) | unpainted_tie_flag_bit;
    return cached_file_material(material_cache, material_loader, nullptr, &texture, &material_flags);
}

engine::IntrusivePointer<engine::RefObject> find_material(void* material_cache, void* material_loader, engine::FilePath const& path) {
    auto& table = *static_cast<PathTable*>(material_cache);
    for (auto* entry = table.entries.data(); entry != table.entries.data() + table.entries.size(); ++entry) {
        auto const* const key = entry->path_key.get();
        if (key == nullptr || key->text != path.text) {
            continue;
        }
        return entry->material;
    }
    auto program = load_shader_program(material_loader, path, false);
    auto& entry = table.append_empty_entry();
    entry.path_key = std::make_unique<engine::FilePath>();
    entry.path_key->assign(path);
    auto* const created = new engine::Material();
    entry.material.reset(created);
    created->set_shader_program(program);
    created->flags |= cached_material_flag;
    created->shrink_to_fit();
    return entry.material;
}

engine::IntrusivePointer<engine::RefObject> cached_textured_material(void* material_cache, void* material_loader, std::uint8_t surface_type,
                                                             bool uses_color_map, std::uint32_t color, char const* first_texture,
                                                             char const* second_texture, char const* third_texture, char const* fourth_texture,
                                                             char const* fifth_texture, std::uint16_t const* flags, float parameter) {
    auto& table = *static_cast<PathTable*>(material_cache);
    for (auto* entry = table.entries.data(); entry != table.entries.data() + table.entries.size(); ++entry) {
        auto const* const key = entry->texture_key.get();
        if (key == nullptr ||
            !key->matches(surface_type, uses_color_map, color, first_texture, second_texture, third_texture, fourth_texture, fifth_texture, *flags, parameter)) {
            continue;
        }
        return entry->material;
    }
    TexturedMaterialRequest request;
    auto& entry = table.append_empty_entry();
    entry.texture_key = std::make_unique<MaterialCacheTextureKey>();
    auto* const created_key = entry.texture_key.get();
    created_key->surface_type = surface_type;
    created_key->uses_color_map = uses_color_map;
    created_key->parameter = parameter;
    created_key->flags = *flags;
    if (uses_color_map) {
        created_key->color = static_cast<std::int32_t>(color);
        assign_texture(created_key->textures[1], request.texture(MaterialTextureSlot::color), second_texture);
    } else {
        created_key->color = static_cast<std::int32_t>(0xff000000);
    }
    assign_texture(created_key->textures[0], request.texture(MaterialTextureSlot::diffuse), first_texture);
    assign_texture(created_key->textures[2], request.texture(MaterialTextureSlot::normal), third_texture);
    assign_texture(created_key->textures[3], request.texture(MaterialTextureSlot::specular), fourth_texture);
    assign_texture(created_key->textures[4], request.texture(MaterialTextureSlot::signed_add), fifth_texture);
    request.uses_color_map = uses_color_map;
    request.parameter = parameter;
    request.pbr_workflow = false;
    request.flags = entry.texture_key->flags;
    request.color = static_cast<std::int32_t>(color);
    entry.material = textured_material(material_loader, surface_type, request, {});
    ASSERT(entry.material != nullptr);
    auto& material = static_cast<engine::Material&>(*entry.material);
    material.flags |= cached_material_flag;
    material.shrink_to_fit();
    return entry.material;
}
}
