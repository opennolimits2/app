#include "engine/lightwave/surface_lwo2.hpp"

#include "engine/job_state.hpp"
#include "engine/lightwave/lightwave_conversion.hpp"
#include "engine/material.hpp"
#include "engine/ref_object.hpp"
#include "engine/scalar_math.hpp"

#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::lightwave {
namespace {
constexpr std::uint32_t double_sided_flags = 0x80;

constexpr std::uint32_t color_texture_flag = 0x100000;

constexpr std::uint32_t texture_flag = 0x4;

constexpr std::uint16_t reflection_options_mask = 0xfffe;

constexpr std::uint16_t reflection_options_value = 0x2;
}

std::uint8_t Surface_LWO2::fraction_to_byte(float fraction) {
    if (!(fraction > 0.0f)) {
        return 0;
    }
    if (fraction >= 1.0f) {
        return 0xff;
    }
    return static_cast<std::uint8_t>(round_to_integer(fraction * 255.0f));
}

IMAPSurfaceBlock_LWO2 const* Surface_LWO2::first_enabled_image_block(std::vector<std::unique_ptr<IMAPSurfaceBlock_LWO2>> const& blocks) {
    auto const count = static_cast<std::int32_t>(blocks.size());
    if (count < 1) {
        return nullptr;
    }
    IMAPSurfaceBlock_LWO2 const* first = nullptr;
    for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
        auto const* block = blocks[index].get();
        if (!block->enabled || !block->is_image_map) {
            continue;
        }
        if (first == nullptr || block->ordinal_precedes(*first)) {
            first = block;
        }
    }
    return first;
}

void Surface_LWO2::convert_surface(JobState& job, Object_LWO2 const* object, SurfaceConversion_LWO2* conversion, bool double_sided_allowed) const {
    auto material = Material::create();
    std::unique_ptr<MaterialTextures> textures;
    material->reset();
    material->flags = 0;
    if (double_sided_allowed && double_sided) {
        material->flags = double_sided_flags;
    }
    material->set_name(name);
    auto const* const color_block = first_enabled_image_block(color_blocks);
    auto const* const diffuse_block = first_enabled_image_block(diffuse_blocks);
    bool has_color_texture = false;
    auto const* const texture_block = color_block != nullptr ? color_block : diffuse_block;
    if (texture_block != nullptr) {
        texture_block->copy_mapping(conversion->uv_map, conversion->projection, conversion->center, conversion->size, conversion->rotation,
                                    conversion->wrap_width, conversion->wrap_height);
        auto const* const clip = object->still_clip_with_file(texture_block->image);
        if (clip != nullptr) {
            FilePath path;
            resolve_clip_path(job, clip->file_name, path);
            material->set_texture(path);
            material->flags |= texture_flag;
            has_color_texture = color_block != nullptr;
        }
    }
    if (auto const* const bump_block = first_enabled_image_block(bump_blocks); bump_block != nullptr) {
        bump_block->copy_mapping(conversion->further_layers[0].uv_map, conversion->further_layers[0].projection, conversion->further_layers[0].center,
                                 conversion->further_layers[0].size, conversion->further_layers[0].rotation, conversion->further_layers[0].wrap_width,
                                 conversion->further_layers[0].wrap_height);
        auto const* const clip = object->still_clip_with_file(bump_block->image);
        if (clip != nullptr) {
            FilePath path;
            resolve_clip_path(job, clip->file_name, path);
            textures = make_material_textures();
            textures->set_bump_map(path, 1.0f);
            textures->bump_height_scale = bump;
        }
    }
    if (has_vertex_color()) {
        conversion->vertex_color_intensity = vertex_color_intensity;
        auto& map = !vertex_color_has_alpha ? conversion->rgb_map : conversion->rgba_map;
        map = vertex_color_map;
    }
    if (has_color_texture) {
        material->flags |= color_texture_flag;
    }
    PackedColor packed_color;
    packed_color.set_red_fraction(color.x * diffuse);
    packed_color.set_green_fraction(color.y * diffuse);
    packed_color.set_blue_fraction(color.z * diffuse);
    packed_color.set_alpha(fraction_to_byte(1.0f - transparency));
    material->color = packed_color.channels;
    auto const specular_byte = fraction_to_byte(specular);
    float specular_exponent = 0;
    if (specular * 255.0f >= 1.0f) {
        specular_exponent = static_cast<float>(std::exp2(static_cast<double>(glossiness) * 10.0 + 2.0));
        if (specular_exponent > 128.0f) {
            specular_exponent = 128.0f;
        }
    }
    auto const shininess = round_to_integer(specular_exponent);
    auto const bounded_shininess = shininess < 0x80 ? shininess : 0x80;
    material->set_specular(static_cast<std::uint32_t>(specular_byte) * 0x10101u | 0xff000000u, bounded_shininess > 0 ? bounded_shininess : 0);
    if (reflection > 0.0f && reflection_image != 0 && (reflection_options & reflection_options_mask) == reflection_options_value) {
        if (auto const* const clip = object->still_clip_with_file(reflection_image); clip != nullptr) {
            FilePath path;
            resolve_clip_path(job, clip->file_name, path);
            if (textures == nullptr) {
                textures = make_material_textures();
            }
            textures->set_reflection_map(path);
            textures->reflection_strength = static_cast<std::uint8_t>(static_cast<std::int32_t>((reflection < 1.0f ? reflection : 1.0f) * 255.0f));
        }
    }
    if (textures != nullptr) {
        material->set_textures(textures);
    }
    conversion->reference.pointer = IntrusivePointer<RefObject>::retained(material.get());
}

std::unique_ptr<Surface_LWO2> Surface_LWO2::create(std::string const& name) {
    auto created = std::make_unique<Surface_LWO2>();
    created->name = name;
    return created;
}

void Surface_LWO2::set_source(std::string const& source_name) {
    source = source_name;
}

void Surface_LWO2::set_vertex_color(bool has_alpha, std::string const& map_name, float intensity) {
    vertex_color_intensity = intensity;
    vertex_color_has_alpha = has_alpha;
    vertex_color_map = map_name;
}

bool Surface_LWO2::has_vertex_color() const {
    return !vertex_color_map.empty();
}

Surface_LWO2::~Surface_LWO2() {
    color_blocks.clear();
    diffuse_blocks.clear();
    bump_blocks.clear();
}
}
