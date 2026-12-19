#include "engine/scene_material_chunk.hpp"

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/material.hpp"
#include "engine/material_shader.hpp"
#include "engine/scene_model_chunks.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace engine {
namespace {
constexpr std::uint32_t LEADING_PADDING = 0x7c;

constexpr std::uint32_t TEXTURE_PADDING = 0x10;

constexpr std::uint32_t AFTER_REFLECTION_PADDING = 0xf;

constexpr std::uint32_t BUMP_PADDING = 0xc;

constexpr std::uint32_t RESERVED_PAIR_COUNT = 7;

constexpr std::uint32_t TRAILING_PADDING = 0x80;

constexpr std::uint32_t texture_present_bit = 0x1;

constexpr std::uint32_t reflection_present_bit = 0x400;

constexpr std::uint32_t BUMP_MISSING_BIT = 0x800;

constexpr std::uint32_t PLAIN_BUMP_BIT = 0x800;
}

SceneMaterialChunk::SceneMaterialChunk(Material* new_material, Model* new_model,
                                                  std::shared_ptr<MaterialIdentifiers> const& new_identifiers) : identifiers(new_identifiers) {
    material = IntrusivePointer<Material>::retained(new_material);
    model = IntrusivePointer<Model>::retained(new_model);
}

SceneMaterialChunk::~SceneMaterialChunk() {
    identifiers.reset();
}

ChunkedFileChunk* SceneMaterialChunk::create_sub_chunk(File*, std::uint32_t, std::uint32_t, ChunkedFileChunkOwner*) {
    return nullptr;
}

ChunkedFileChunk* SceneMaterialChunk::sub_chunk(File*, std::uint32_t, ChunkedFileChunkOwner*) const {
    return nullptr;
}

void SceneMaterialChunk::write(File* file) const {
    auto const* const textures = material->textures != nullptr ? material->textures.get() : &default_material_textures();
    ChunkedFile::write_text(file, material->name.c_str());
    std::uint32_t const material_flags = material->flags;
    std::uint32_t word = material_flags & 8;
    word |= material->texture.text.empty() ? 0 : texture_present_bit;
    word |= (material_flags >> 15) & 0x20;
    word = (word & ~0x100u) | (((material_flags >> 2) & 1) << 8);
    word ^= 8;
    if (!textures->reflection_map.text.empty()) {
        word |= reflection_present_bit;
    }
    if (!has_flag(textures->bump_map_options, BumpMapOption::height_map)) {
        word |= BUMP_MISSING_BIT;
    }
    ChunkedFile::write_uint32(file, word);
    ChunkedFile::write_uint32(file, 0);
    ChunkedFile::write_uint32(file, material->color);
    ChunkedFile::write_uint32(file, material->specular_color());
    PackedColor opaque_color{.channels = material->color};
    opaque_color.set_alpha(0xff);
    ChunkedFile::write_uint32(file, opaque_color.channels);
    ChunkedFile::write_uint32(file, 0xff000000);
    ChunkedFile::write_uint8(file, 0);
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(material->shininess()));
    auto* const lightmap = material->lightmap();
    std::uint32_t lightmap_number = 0;
    if (lightmap != nullptr) {
        auto const lightmap_count = static_cast<std::int32_t>(model->lightmap_count());
        if (lightmap_count >= 1) {
            std::int32_t position = 0;
            for (;;) {
                RefObject* found = nullptr;
                {
                    auto candidate = model->lightmap_reference(position);
                    found = candidate.get();
                }
                ++position;
                if (found == lightmap) {
                    lightmap_number = static_cast<std::uint32_t>(position);
                    break;
                }
                if (lightmap_count == position) {
                    break;
                }
            }
        }
    }
    ChunkedFile::write_uint32(file, lightmap_number);
    ChunkedFile::write_padding(file, LEADING_PADDING);
    std::string text;
    text = material->texture.text;
    ChunkedFile::write_string(file, text);
    ChunkedFile::write_uint8(file, 0xff);
    ChunkedFile::write_padding(file, AFTER_REFLECTION_PADDING);
    ChunkedFile::write_text(file, "");
    ChunkedFile::write_padding(file, TEXTURE_PADDING);
    text = textures->bump_map.text;
    ChunkedFile::write_string(file, text);
    ChunkedFile::write_float(file, textures->bump_height_scale);
    ChunkedFile::write_padding(file, BUMP_PADDING);
    ChunkedFile::write_text(file, "");
    ChunkedFile::write_padding(file, TEXTURE_PADDING);
    text = textures->reflection_map.text;
    ChunkedFile::write_string(file, text);
    ChunkedFile::write_uint8(file, textures->reflection_strength);
    ChunkedFile::write_padding(file, AFTER_REFLECTION_PADDING);
    for (std::uint32_t pair = 0; pair != RESERVED_PAIR_COUNT; ++pair) {
        ChunkedFile::write_text(file, "");
        ChunkedFile::write_padding(file, TEXTURE_PADDING);
    }
    ChunkedFile::write_padding(file, TRAILING_PADDING);
}

void SceneMaterialChunk::read(File* file) {
    std::string text;
    std::unique_ptr<MaterialTextures> textures = make_material_textures();
    if (auto const* const previous = material->textures.get(); previous != nullptr) {
        textures->reflection_map.assign(previous->reflection_map);
        textures->bump_map.assign(previous->bump_map);
        textures->metallic_roughness_map.assign(previous->metallic_roughness_map);
        textures->ambient_occlusion_map.assign(previous->ambient_occlusion_map);
        textures->emission_map.assign(previous->emission_map);
        textures->bump_height_scale = previous->bump_height_scale;
        textures->bump_map_extra_data = previous->bump_map_extra_data;
        textures->metallic_roughness_map_extra_data = previous->metallic_roughness_map_extra_data;
        textures->ambient_occlusion_map_extra_data = previous->ambient_occlusion_map_extra_data;
        textures->emission_map_extra_data = previous->emission_map_extra_data;
        textures->bump_map_options = previous->bump_map_options;
        textures->reflection_strength = previous->reflection_strength;
    }
    ChunkedFile::read_string(file, &text);
    material->set_name(text);
    auto const word = ChunkedFile::read_uint32(file);
    std::uint32_t flags = word & 8;
    flags |= ((word >> 5) & 1) << 20;
    flags |= (word >> 6) & 4;
    flags ^= 8;
    material->flags = flags;
    ChunkedFile::read_uint32(file);
    material->color = ChunkedFile::read_uint32(file);
    PackedColor specular{.channels = ChunkedFile::read_uint32(file)};
    specular.set_alpha(0xff);
    ChunkedFile::read_uint32(file);
    ChunkedFile::read_uint32(file);
    ChunkedFile::read_uint8(file);
    auto const shininess = ChunkedFile::read_uint8(file);
    material->set_specular(specular.channels, shininess);
    auto const lightmap_number = ChunkedFile::read_uint32(file);
    if (lightmap_number != 0 && identifiers != nullptr) {
        identifiers->lightmap_by_material.try_emplace(IntrusivePointer<RefObject>::retained(material.get())).first->second = lightmap_number;
    }
    ChunkedFile::skip(file, LEADING_PADDING);
    ChunkedFile::read_string(file, &text);
    ChunkedFile::skip(file, TEXTURE_PADDING);
    FilePath texture_path(text);
    material->set_texture_moved(texture_path);
    ChunkedFile::read_string(file, nullptr);
    ChunkedFile::skip(file, TEXTURE_PADDING);
    ChunkedFile::read_string(file, &text);
    auto const bump_height_scale = ChunkedFile::read_float(file);
    if (!text.empty()) {
        auto* const target = textures.get();
        FilePath bump_path(text);
        if ((word & PLAIN_BUMP_BIT) != 0) {
            target->set_plain_bump_map(bump_path);
        } else {
            target->set_bump_map(bump_path, bump_height_scale);
        }
    }
    ChunkedFile::skip(file, BUMP_PADDING);
    ChunkedFile::read_string(file, nullptr);
    ChunkedFile::skip(file, TEXTURE_PADDING);
    ChunkedFile::read_string(file, &text);
    auto* const target = textures.get();
    FilePath reflection_path(text);
    target->set_reflection_map(reflection_path);
    target->reflection_strength = ChunkedFile::read_uint8(file);
    ChunkedFile::skip(file, AFTER_REFLECTION_PADDING);
    for (std::uint32_t pair = 0; pair != RESERVED_PAIR_COUNT; ++pair) {
        ChunkedFile::read_string(file, nullptr);
        ChunkedFile::skip(file, TEXTURE_PADDING);
    }
    ChunkedFile::skip(file, TRAILING_PADDING);
    std::unique_ptr<MaterialTextures> transfer = std::move(textures);
    material->set_textures(transfer);
}
}
